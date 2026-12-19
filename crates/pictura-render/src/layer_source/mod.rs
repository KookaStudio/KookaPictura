//! Content-keyed cache for per-layer render sources and effect passes.
//!
//! One process-wide map from a content key to an `Arc<Slot>`. A lookup holds
//! the map lock only long enough to clone the slot, and the build runs outside
//! every lock, so a recursive source (an embedded document composited by the
//! renderer) cannot deadlock the cache. A rayon worker never waits on another
//! caller's in-flight build (see [`Slot::resolve`]). There is no thread-local
//! front cache: lookups happen once per layer per composite, not once per
//! pixel, and a front cache would defeat the byte budget.

use std::collections::hash_map::DefaultHasher;
use std::hash::{Hash, Hasher};
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::{Arc, Condvar, Mutex, OnceLock};

use pictura_codec::PUPPET_WARP_FILTER_ID;
use pictura_core::{Document, Layer, PixelBuffer, PsdRect, SmartObject};

use crate::layer_effects::{EffectPass, LayerEffects};

mod blocks;
#[cfg(any(feature = "gpu", test))]
pub(crate) use blocks::merged_over;
pub(crate) mod key;
mod moved;
mod stack;
#[cfg(test)]
pub(crate) use stack::source_info_decodes;
pub(crate) use stack::{embedded_source_info, remember_valid_source, stack_frame_count};
#[cfg(test)]
mod budget_tests;
#[cfg(test)]
mod editor_tests;
#[cfg(test)]
pub(crate) use blocks::{pass_count, PASS_BLOCK, PASS_PIXEL_BYTES};
#[cfg(test)]
mod preview_tests;
#[cfg(test)]
mod stack_tests;
#[cfg(test)]
mod tests;

/// The default resident-byte budget.
const DEFAULT_BUDGET: usize = 256 * 1024 * 1024;
/// Hard cap on map entries, so zero-byte misses cannot grow it forever.
const MAX_ENTRIES: usize = 4096;
static BUDGET: AtomicUsize = AtomicUsize::new(DEFAULT_BUDGET);

fn budget() -> usize {
    BUDGET.load(Ordering::Relaxed)
}

/// The share of the budget pass blocks may hold (#1952): a large styled layer
/// meets many blocks, and they must not flush the other kinds' entries.
fn block_budget() -> usize {
    budget() / 2
}

#[derive(Clone, Copy, PartialEq, Eq)]
enum Kind {
    Embedded,
    EditedPlacement,
    Thumbnail,
    Filtered,
    Text,
    Effects,
    Passes,
    /// One document block of a large layer's passes (#1952).
    PassBlock,
    #[cfg_attr(not(any(feature = "gpu", test)), allow(dead_code))]
    Composited,
}

#[derive(Clone, Copy, PartialEq, Eq)]
struct Key {
    kind: Kind,
    hash: u64,
}

impl Key {
    fn new(kind: Kind, hash: u64) -> Self {
        Self { kind, hash }
    }
}

pub(crate) enum Artifact {
    Missing,
    Buffer(Arc<PixelBuffer>),
    Effects(Arc<LayerEffects>),
    Passes(Arc<LayerPasses>),
}

impl Artifact {
    fn size(&self) -> usize {
        match self {
            Self::Missing => 0,
            Self::Buffer(buffer) => buffer.data.len(),
            Self::Effects(_) => std::mem::size_of::<LayerEffects>(),
            Self::Passes(passes) => passes.size(),
        }
    }
}

impl Clone for Artifact {
    fn clone(&self) -> Self {
        match self {
            Self::Missing => Self::Missing,
            Self::Buffer(buffer) => Self::Buffer(Arc::clone(buffer)),
            Self::Effects(effects) => Self::Effects(Arc::clone(effects)),
            Self::Passes(passes) => Self::Passes(Arc::clone(passes)),
        }
    }
}

/// The pass groups a layer's effects build, in draw order.
#[derive(Default)]
pub(crate) struct LayerPasses {
    pub(crate) below: Vec<EffectPass>,
    /// Interior effects that fold into the layer colour when `infx` is on.
    pub(crate) fold: Vec<EffectPass>,
    pub(crate) above: Vec<EffectPass>,
    /// For passes served from blocks, the blocks whose groups the three above
    /// concatenate; empty when the groups were built as one.
    #[cfg_attr(not(any(feature = "gpu", test)), allow(dead_code))]
    blocks: Vec<Arc<LayerPasses>>,
    /// The layer origin the passes were built at, so a lookup for the layer
    /// at another origin can shift them (#1956).
    origin: [i32; 2],
}

impl LayerPasses {
    fn size(&self) -> usize {
        self.below
            .iter()
            .chain(&self.fold)
            .chain(&self.above)
            .map(EffectPass::size)
            .sum()
    }
}

/// A cached buffer and the document-space rectangle it covers.
pub(crate) struct CachedBuffer {
    pub(crate) rect: PsdRect,
    pub(crate) buffer: Arc<PixelBuffer>,
    /// A content identity for the buffer, so the GPU resident store can key an
    /// upload without plane stamps.
    #[cfg_attr(not(any(feature = "gpu", test)), allow(dead_code))]
    pub(crate) content: u64,
    /// Whether a whole-document composite may retain the upload. A pattern
    /// fill reads the document pattern library, which the key does not cover.
    #[cfg_attr(not(any(feature = "gpu", test)), allow(dead_code))]
    pub(crate) retain: bool,
}

enum State {
    Empty,
    /// Claimed by the named thread's build.
    Building(std::thread::ThreadId),
    Ready(Artifact),
}

/// One key's artifact, built at most once by callers outside the worker pool.
struct Slot {
    state: Mutex<State>,
    ready: Condvar,
}

/// Resets an abandoned claim, so a build that panics lets a waiter retry.
struct Claim<'a>(&'a Slot);

impl Drop for Claim<'_> {
    fn drop(&mut self) {
        let mut state = self.0.lock();
        if matches!(*state, State::Building(_)) {
            *state = State::Empty;
        }
        self.0.ready.notify_all();
    }
}

impl Slot {
    fn new() -> Self {
        Self {
            state: Mutex::new(State::Empty),
            ready: Condvar::new(),
        }
    }

    fn lock(&self) -> std::sync::MutexGuard<'_, State> {
        self.state.lock().unwrap_or_else(|e| e.into_inner())
    }

    /// The published artifact, building it on a miss.
    ///
    /// A caller outside the pool waits for an in-flight build instead of
    /// duplicating it. A rayon worker never waits: builds run rayon work, so a
    /// worker waiting inside a join can run a queued job that looks up the key
    /// it is itself building, or one whose build waits on the half of its
    /// join that this worker holds (#1044). Such a worker builds its own copy;
    /// the first artifact published is the one every caller returns. No thread
    /// waits on a build it owns either: a crafted payload whose digest
    /// collides with an enclosing one re-enters its own key.
    fn resolve(&self, build: impl FnOnce() -> Artifact) -> Artifact {
        let job = pictura_core::job::current();
        if job.as_ref().is_some_and(|job| job.cancelled()) {
            return Artifact::Missing;
        }
        let mut state = self.lock();
        if let State::Ready(artifact) = &*state {
            crate::metrics::count_source_hit();
            return artifact.clone();
        }
        crate::metrics::count_source_miss();
        let me = std::thread::current().id();
        if rayon::current_thread_index().is_none() {
            while matches!(*state, State::Building(owner) if owner != me) {
                state = if let Some(job) = &job {
                    let (next, _) = self
                        .ready
                        .wait_timeout(state, std::time::Duration::from_millis(10))
                        .unwrap_or_else(|e| e.into_inner());
                    if job.cancelled() {
                        return Artifact::Missing;
                    }
                    next
                } else {
                    self.ready.wait(state).unwrap_or_else(|e| e.into_inner())
                };
            }
            if let State::Ready(artifact) = &*state {
                return artifact.clone();
            }
        }
        let claim = matches!(*state, State::Empty).then(|| {
            *state = State::Building(me);
            Claim(self)
        });
        drop(state);
        let built = build();
        let publish = || {
            let mut state = self.lock();
            match &*state {
                State::Ready(first) => first.clone(),
                State::Empty | State::Building(_) => {
                    *state = State::Ready(built.clone());
                    built
                }
            }
        };
        let artifact = match &job {
            Some(job) => job.commit_if_active(publish).unwrap_or(Artifact::Missing),
            None => publish(),
        };
        drop(claim);
        artifact
    }
}

struct Entry {
    key: Key,
    cell: Arc<Slot>,
    bytes: usize,
}

struct Cache {
    entries: Vec<Entry>,
    bytes: usize,
}

impl Cache {
    fn new() -> Self {
        Self {
            entries: Vec::new(),
            bytes: 0,
        }
    }

    fn touch(&mut self, i: usize) -> Arc<Slot> {
        let entry = self.entries.remove(i);
        let cell = Arc::clone(&entry.cell);
        self.entries.push(entry);
        cell
    }

    /// Evict the least recently used pass blocks while they exceed their
    /// share or the cache exceeds the budget, so a block makes room among
    /// blocks before it evicts any other kind's entry.
    fn evict_blocks(&mut self) {
        let is_block = |entry: &Entry| entry.key.kind == Kind::PassBlock && entry.bytes > 0;
        let mut blocks: usize = self
            .entries
            .iter()
            .filter(|e| is_block(e))
            .map(|e| e.bytes)
            .sum();
        let mut j = 0;
        while (blocks > block_budget() || self.bytes > budget()) && j < self.entries.len() {
            if is_block(&self.entries[j]) {
                let entry = self.entries.remove(j);
                blocks -= entry.bytes;
                self.bytes = self.bytes.saturating_sub(entry.bytes);
            } else {
                j += 1;
            }
        }
    }

    fn note_size(&mut self, key: Key, size: usize) {
        let Some(i) = self.entries.iter().position(|entry| entry.key == key) else {
            return;
        };
        self.bytes = self.bytes.saturating_sub(self.entries[i].bytes);
        self.entries[i].bytes = 0;
        if size > budget() {
            self.entries.remove(i);
            crate::metrics::set_source_bytes(self.bytes);
            return;
        }
        self.entries[i].bytes = size;
        self.bytes += size;
        // A chain touches its input during construction. Admit the completed
        // result after that input, or it evicts itself when only one fits.
        if key.kind == Kind::Filtered && i + 1 < self.entries.len() {
            self.touch(i);
        }
        if key.kind == Kind::PassBlock {
            self.evict_blocks();
        }
        while (self.bytes > budget() || self.entries.len() > MAX_ENTRIES)
            && !self.entries.is_empty()
        {
            let entry = self.entries.remove(0);
            self.bytes = self.bytes.saturating_sub(entry.bytes);
        }
        crate::metrics::set_source_bytes(self.bytes);
    }
}

fn cache() -> &'static Mutex<Cache> {
    static CACHE: OnceLock<Mutex<Cache>> = OnceLock::new();
    CACHE.get_or_init(|| Mutex::new(Cache::new()))
}

/// Test-only purge lock: a cache test can hold this so another test's
/// `purge_source_cache` cannot clear the entry it is asserting on. Lookups are
/// not gated, so rayon workers never block on it.
#[cfg(test)]
static PURGE_LOCK: Mutex<()> = Mutex::new(());

#[cfg(test)]
thread_local! {
    static HOLDING_PURGE_LOCK: std::cell::Cell<bool> = const { std::cell::Cell::new(false) };
}

#[cfg(test)]
pub(crate) struct CacheTestGuard {
    _guard: std::sync::MutexGuard<'static, ()>,
}

#[cfg(test)]
impl Drop for CacheTestGuard {
    fn drop(&mut self) {
        HOLDING_PURGE_LOCK.with(|h| h.set(false));
    }
}

/// Hold the purge lock for the rest of the test's cache-sensitive section.
#[cfg(test)]
pub(crate) fn cache_test_guard() -> CacheTestGuard {
    HOLDING_PURGE_LOCK.with(|h| h.set(true));
    CacheTestGuard {
        _guard: PURGE_LOCK.lock().unwrap_or_else(|e| e.into_inner()),
    }
}

fn lookup(key: Key, build: impl FnOnce() -> Artifact) -> Artifact {
    let cell = {
        let mut cache = cache().lock().unwrap_or_else(|e| e.into_inner());
        let found = cache.entries.iter().position(|entry| entry.key == key);
        match found {
            Some(i) => cache.touch(i),
            None => {
                let cell = Arc::new(Slot::new());
                cache.entries.push(Entry {
                    key,
                    cell: Arc::clone(&cell),
                    bytes: 0,
                });
                cell
            }
        }
    };
    let artifact = cell.resolve(build);
    if pictura_core::job::current().is_some_and(|job| job.cancelled()) {
        return artifact;
    }
    let mut cache = cache().lock().unwrap_or_else(|e| e.into_inner());
    cache.note_size(key, artifact.size());
    artifact
}

#[cfg(test)]
thread_local! {
    static PREFIX_REUSES: std::cell::Cell<usize> = const { std::cell::Cell::new(0) };
}

fn cached_buffer_if_ready(kind: Kind, hash: u64) -> Option<Arc<PixelBuffer>> {
    let cell = {
        let mut cache = cache().lock().unwrap_or_else(|e| e.into_inner());
        let i = cache
            .entries
            .iter()
            .position(|entry| entry.key == Key::new(kind, hash))?;
        cache.touch(i)
    };
    let state = cell.lock();
    match &*state {
        State::Ready(Artifact::Buffer(buffer)) => Some(buffer.clone()),
        _ => None,
    }
}

/// Drop every cached artifact. The next request rebuilds it.
pub fn purge_source_cache() {
    #[cfg(test)]
    let _guard = if HOLDING_PURGE_LOCK.with(|h| h.get()) {
        None
    } else {
        Some(PURGE_LOCK.lock().unwrap_or_else(|e| e.into_inner()))
    };
    let mut cache = cache().lock().unwrap_or_else(|e| e.into_inner());
    cache.entries.clear();
    cache.bytes = 0;
    crate::metrics::set_source_bytes(0);
    stack::purge_source_infos();
}

fn cached_buffer(
    kind: Kind,
    hash: u64,
    build: impl FnOnce() -> Option<PixelBuffer>,
) -> Option<Arc<PixelBuffer>> {
    match lookup(Key::new(kind, hash), || match build() {
        Some(buffer) => Artifact::Buffer(Arc::new(buffer)),
        None => Artifact::Missing,
    }) {
        Artifact::Buffer(buffer) => Some(buffer),
        Artifact::Missing => None,
        Artifact::Effects(_) | Artifact::Passes(_) => {
            debug_assert!(false, "cache kind collision");
            None
        }
    }
}

/// The deepest embedded object that still decodes. A payload comes from the
/// opened file, so nesting is attacker-controlled; each level renders on the
/// stack of the level that encloses it.
pub(crate) const MAX_EMBED_NESTING: u8 = 8;

/// The decoded embedded source of `so` at its own resolution, or `None` when
/// it is not an embedded object, has an empty payload, does not decode, or is
/// nested deeper than [`MAX_EMBED_NESTING`].
pub(crate) fn embedded_source(so: &SmartObject, doc: &Document) -> Option<Arc<PixelBuffer>> {
    if so.kind != pictura_core::SmartObjectKind::Embedded || so.nesting >= MAX_EMBED_NESTING {
        return None;
    }
    so.payload().filter(|p| !p.is_empty())?;
    cached_buffer(Kind::Embedded, key::embedded_key(so, doc), || {
        let src = stack::stack_or_merged(so)?;
        Some(crate::document_ops::source_in_document_mode(doc, src))
    })
}

/// The embedded source as decoded, before any host-document mapping: what
/// Place records CMYK encodings from. Not cached.
pub(crate) fn decoded_embedded_source(so: &SmartObject) -> Option<PixelBuffer> {
    if so.kind != pictura_core::SmartObjectKind::Embedded || so.nesting >= MAX_EMBED_NESTING {
        return None;
    }
    so.payload().filter(|p| !p.is_empty())?;
    stack::stack_or_merged(so)
}

/// Unfiltered pixels for sampling a channel-less Smart Object. Prefer the
/// worker's exact placement when the native source exceeds the cache budget.
pub(crate) fn unfiltered_smart_source(layer: &Layer, doc: &Document) -> Option<Arc<PixelBuffer>> {
    let source = layer.smart_object()?;
    ready_edited_placement(source, doc, layer.rect).or_else(|| embedded_source(source, doc))
}

/// Sample the unfiltered source for the Layers panel. On a cold miss retain
/// only a preview, so a thumbnail cannot displace a large Camera Raw result
/// by admitting another full-resolution image.
pub fn smart_object_thumbnail_source(
    layer: &Layer,
    width: i32,
    height: i32,
) -> Option<Arc<PixelBuffer>> {
    let source = layer.smart_object()?;
    if source.kind != pictura_core::SmartObjectKind::Embedded || source.nesting >= MAX_EMBED_NESTING
    {
        return None;
    }
    if let Some(buffer) = ready_buffer(Key::new(
        Kind::EditedPlacement,
        edited_placement_key(source, None, layer.rect),
    ))
    .or_else(|| {
        ready_buffer(Key::new(
            Kind::Embedded,
            key::embedded_key_for_host(source, None),
        ))
    }) {
        return Some(buffer);
    }
    let rect = PsdRect {
        left: 0,
        top: 0,
        right: width,
        bottom: height,
    };
    cached_buffer(
        Kind::Thumbnail,
        edited_placement_key(source, None, rect),
        || {
            let pixels = stack::stack_or_merged(source)?;
            crate::smart_source::scale_smart_source(&pixels, rect, rect)
        },
    )
}

pub(crate) fn warm_edited_filters(layer: &Layer, doc: &Document) {
    let Some(source) = layer.smart_object() else {
        return;
    };
    if !source.smart_filters_enabled || !crate::composite_route::smart_filters_apply(layer) {
        return;
    }
    let Some((_, working, _)) = filtered_source_key(layer, doc) else {
        return;
    };
    let bytes = working.width() as u64 * working.height() as u64 * 4;
    if bytes <= budget() as u64
        && (embedded_source_if_ready(source, doc).is_some()
            || ready_edited_placement(source, doc, layer.rect).is_some())
    {
        let _ = filtered_source(layer, doc);
    }
}

/// Prepare the pixels for a validated editor revision without decoding it
/// twice. Do not build an artifact the byte-budgeted cache cannot keep.
pub(crate) fn warm_edited_source(
    source: &SmartObject,
    doc: &Document,
    placement: PsdRect,
    mut embedded: Document,
) {
    remember_valid_source(source, &embedded);
    let bytes = u64::from(embedded.width) * u64::from(embedded.height) * 4;
    if source.nesting >= MAX_EMBED_NESTING {
        return;
    }
    let key = if bytes <= budget() as u64 {
        (Kind::Embedded, key::embedded_key(source, doc))
    } else {
        let placed_bytes = u64::from(placement.width().max(0) as u32)
            * u64::from(placement.height().max(0) as u32)
            * 4;
        if placed_bytes == 0 || placed_bytes > budget() as u64 {
            return;
        }
        (
            Kind::EditedPlacement,
            edited_placement_key(source, key::host_key(doc), placement),
        )
    };
    let _ = cached_buffer(key.0, key.1, || {
        set_embedded_nesting(&mut embedded, source.nesting);
        let buffer = stack::stack_or_merged_document(&embedded, source.stack_mode)?;
        let buffer = crate::document_ops::source_in_document_mode(doc, buffer);
        match key.0 {
            Kind::EditedPlacement => {
                crate::smart_source::scale_smart_source(&buffer, placement, placement)
            }
            _ => Some(buffer),
        }
    });
}

fn edited_placement_key(source: &SmartObject, host: Option<u64>, placement: PsdRect) -> u64 {
    let mut hasher = DefaultHasher::new();
    key::embedded_key_for_host(source, host).hash(&mut hasher);
    placement.width().hash(&mut hasher);
    placement.height().hash(&mut hasher);
    hasher.finish()
}

pub(crate) fn ready_edited_placement(
    source: &SmartObject,
    doc: &Document,
    rect: PsdRect,
) -> Option<Arc<PixelBuffer>> {
    if source.kind != pictura_core::SmartObjectKind::Embedded || source.nesting >= MAX_EMBED_NESTING
    {
        return None;
    }
    ready_buffer(Key::new(
        Kind::EditedPlacement,
        edited_placement_key(source, key::host_key(doc), rect),
    ))
}

#[cfg(test)]
thread_local! {
    static FILTER_BUILDS: std::cell::Cell<usize> = const { std::cell::Cell::new(0) };
    static SOURCE_RASTER_DECODES: std::cell::Cell<usize> = const { std::cell::Cell::new(0) };
}

/// Decode the payload and stamp every nested smart object with its depth.
pub(super) fn decode_payload(so: &SmartObject) -> Option<Document> {
    let _span = crate::metrics::phase("embedded_decode", true);
    #[cfg(test)]
    SOURCE_RASTER_DECODES.with(|count| count.set(count.get() + 1));
    let mut embedded = pictura_codec::read_psd(so.payload()?).ok()?;
    remember_valid_source(so, &embedded);
    set_embedded_nesting(&mut embedded, so.nesting);
    Some(embedded)
}

fn set_embedded_nesting(embedded: &mut Document, nesting: u8) {
    // The depth travels in the data, not the call stack: a nested composite
    // may run on another pool thread.
    let mut stacks = vec![&mut embedded.layers];
    while let Some(stack) = stacks.pop() {
        for layer in stack.iter_mut() {
            pictura_codec::edit_layer(layer, |parts| {
                if let Some(inner) = parts.smart_object.as_mut() {
                    inner.nesting = nesting + 1;
                }
            });
            if let Some(children) = layer.children_mut() {
                stacks.push(children);
            }
        }
    }
}

/// The decoded document's stored merged source, or its composited layers.
pub(super) fn merged_source(embedded: &Document) -> Option<PixelBuffer> {
    let comp = embedded.composite.buffer();
    let usable = comp.width > 0
        && comp.height > 0
        && comp.channels >= 1
        && comp.data.len() == comp.width as usize * comp.height as usize * comp.channels as usize;
    if embedded.composite.merged_output() && usable {
        // ponytail: depth-1 Bitmap extras stay packed, not 8-bit alpha.
        let merged = embedded.source.mode() != Some(pictura_core::ColorMode::Bitmap);
        if merged {
            with_merged_alpha(comp, &embedded.channels)
        } else {
            Some(comp.clone())
        }
    } else {
        Some(crate::composite_rgba(embedded))
    }
}

/// The decoded Smart Object document at its own size, including merged alpha.
pub fn smart_object_document_pixels(embedded: &Document) -> Option<PixelBuffer> {
    merged_source(embedded)
}

/// The stored merged composite with its first extra merged plane appended as
/// alpha. `read_psd` splits the merged image data into color planes and
/// document-level extra planes, so a flattened transparent source carries its
/// transparency in `channels`, not in `composite`.
///
/// ponytail: the first extra merged plane is treated as transparency, matching
/// `materialize_merged_composite`. A saved-selection or spot plane is
/// indistinguishable here; upgrade by reading alpha-channel metadata or a
/// background-layer discriminator if a real file shows it.
fn allocate_source_buffer(width: u32, height: u32, channels: u8) -> Option<PixelBuffer> {
    let Some(job) = pictura_core::job::current() else {
        return Some(PixelBuffer::new(width, height, channels));
    };
    let len = (width as usize)
        .checked_mul(height as usize)?
        .checked_mul(channels as usize)?;
    let mut data = Vec::new();
    data.try_reserve_exact(len).ok()?;
    while data.len() < len {
        if job.cancelled() {
            return None;
        }
        data.resize(data.len().saturating_add(4096).min(len), 0);
    }
    Some(PixelBuffer {
        width,
        height,
        channels,
        data: data.into(),
    })
}

fn with_merged_alpha(
    comp: &PixelBuffer,
    channels: &[pictura_core::Channel],
) -> Option<PixelBuffer> {
    let plane = comp.width as usize * comp.height as usize;
    if plane == 0 || !matches!(comp.channels, 1 | 3) {
        return Some(comp.clone());
    }
    let Some(alpha) = channels.first().filter(|c| c.data.len() >= plane) else {
        return Some(comp.clone());
    };
    let colors = comp.channels as usize;
    let mut out = allocate_source_buffer(comp.width, comp.height, comp.channels + 1)?;
    let (colour, rest) = out.data.as_mut_slice().split_at_mut(colors * plane);
    if let Some(job) = pictura_core::job::current() {
        for (i, dst) in colour.chunks_mut(4096).enumerate() {
            if job.cancelled() {
                return None;
            }
            comp.data.read_into(i * 4096, dst);
        }
        for (i, dst) in rest.chunks_mut(4096).enumerate() {
            if job.cancelled() {
                return None;
            }
            alpha.data.read_into(i * 4096, dst);
        }
    } else {
        comp.data.read_into(0, colour);
        alpha.data.read_into(0, rest);
    }
    Some(out)
}

/// The smart-filter chain output for `layer` at `layer.rect ∩ document`, or
/// `None` when the embedded source cannot render.
pub(crate) fn filtered_source(layer: &Layer, doc: &Document) -> Option<CachedBuffer> {
    #[cfg(test)]
    crate::composite_plan::counters::note_source_lookup(layer);
    let so = layer.smart_object()?;
    let (rect, source_rect, hash) = filtered_source_key(layer, doc)?;
    let buffer = cached_buffer(Kind::Filtered, hash, || {
        let job = pictura_core::job::current();
        let cancelled = || job.as_ref().is_some_and(|job| job.cancelled());
        let (offset, base) = if source_rect != rect {
            if cancelled() {
                return None;
            }
            (
                0,
                Arc::new(crate::smart_source::render_smart_source(
                    so,
                    doc,
                    layer.rect,
                    source_rect,
                )?),
            )
        } else {
            let mut prefix = None;
            for count in (1..so.smart_filters.len()).rev() {
                if cancelled() {
                    return None;
                }
                let hash = filtered_hash(so, layer.rect, doc, count);
                if let Some(buffer) = cached_buffer_if_ready(Kind::Filtered, hash) {
                    #[cfg(test)]
                    PREFIX_REUSES.with(|reuses| reuses.set(reuses.get() + 1));
                    prefix = Some((count, buffer));
                    break;
                }
            }
            match prefix {
                Some((count, buffer)) => (count, buffer),
                None => (
                    0,
                    Arc::new(crate::smart_source::render_smart_source(
                        so, doc, layer.rect, rect,
                    )?),
                ),
            }
        };
        #[cfg(test)]
        FILTER_BUILDS.with(|count| count.set(count.get() + 1));
        let filtered = crate::smart_filter::apply_smart_filter_chain_in_mode(
            &base,
            &so.smart_filters[offset..],
            so.smart_filters_enabled,
            doc.document_color_mode().into(),
        );
        if cancelled() {
            return None;
        }
        if source_rect == rect {
            Some(filtered)
        } else {
            crop_buffer(&filtered, source_rect, rect)
        }
    })?;
    Some(CachedBuffer {
        rect,
        buffer,
        content: hash,
        retain: true,
    })
}

fn filtered_hash(
    so: &pictura_core::SmartObject,
    rect: PsdRect,
    doc: &Document,
    count: usize,
) -> u64 {
    let mut hasher = DefaultHasher::new();
    key::embedded_key(so, doc).hash(&mut hasher);
    rect_key(rect).hash(&mut hasher);
    doc.width.hash(&mut hasher);
    doc.height.hash(&mut hasher);
    doc.document_color_mode().hash(&mut hasher);
    key::chain_hash_prefix(so, count).hash(&mut hasher);
    hasher.finish()
}

fn crop_buffer(source: &PixelBuffer, source_rect: PsdRect, rect: PsdRect) -> Option<PixelBuffer> {
    let x = usize::try_from(rect.left.checked_sub(source_rect.left)?).ok()?;
    let y = usize::try_from(rect.top.checked_sub(source_rect.top)?).ok()?;
    let width = usize::try_from(rect.width()).ok()?;
    let height = usize::try_from(rect.height()).ok()?;
    if x.checked_add(width)? > source.width as usize
        || y.checked_add(height)? > source.height as usize
    {
        return None;
    }
    let mut out = PixelBuffer::new(width as u32, height as u32, source.channels);
    let source_plane = source.pixel_count();
    let dest_plane = width * height;
    for channel in 0..source.channels as usize {
        for row in 0..height {
            let from = channel * source_plane + (y + row) * source.width as usize + x;
            let to = channel * dest_plane + row * width;
            source.data.read_into(from, &mut out.data[to..to + width]);
        }
    }
    Some(out)
}

fn filtered_source_key(layer: &Layer, doc: &Document) -> Option<(PsdRect, PsdRect, u64)> {
    let so = layer.smart_object()?;
    let rect = layer.rect.clip_to(doc.width, doc.height)?;
    let needs_full_source = rect != layer.rect
        && so.smart_filters.iter().any(|filter| {
            if !filter.enabled {
                return false;
            }
            if filter.filter_id == PUPPET_WARP_FILTER_ID {
                return true;
            }
            if filter.filter_id != pictura_codec::CAMERA_RAW_FILTER_ID {
                return false;
            }
            let settings = pictura_codec::decode_pictura_raw_settings(&filter.options);
            !settings.tools.spots.is_empty()
                || !settings.tools.red_eyes.is_empty()
                || !settings.tools.locals.is_empty()
        });
    let source_rect = if needs_full_source { layer.rect } else { rect };
    Some((
        rect,
        source_rect,
        filtered_hash(so, layer.rect, doc, so.smart_filters.len()),
    ))
}

fn ready_buffer(key: Key) -> Option<Arc<PixelBuffer>> {
    let cell = {
        let mut cache = cache().lock().unwrap_or_else(|e| e.into_inner());
        let index = cache.entries.iter().position(|entry| entry.key == key)?;
        if key.kind == Kind::EditedPlacement {
            cache.touch(index)
        } else {
            Arc::clone(&cache.entries[index].cell)
        }
    };
    let state = cell.state.try_lock().ok()?;
    let State::Ready(Artifact::Buffer(buffer)) = &*state else {
        return None;
    };
    Some(Arc::clone(buffer))
}

/// A ready cached chain only. A miss or in-flight build never starts work.
pub(crate) fn filtered_source_if_ready(layer: &Layer, doc: &Document) -> Option<CachedBuffer> {
    let (rect, _, hash) = filtered_source_key(layer, doc)?;
    let buffer = ready_buffer(Key::new(Kind::Filtered, hash))?;
    Some(CachedBuffer {
        rect,
        buffer,
        content: hash,
        retain: true,
    })
}

pub(crate) fn embedded_source_if_ready(
    so: &SmartObject,
    doc: &Document,
) -> Option<Arc<PixelBuffer>> {
    ready_buffer(Key::new(Kind::Embedded, key::embedded_key(so, doc)))
}

pub(crate) fn source_budget() -> usize {
    budget()
}

/// Set the cache's byte budget (the app derives it from Memory Usage) and
/// evict least-recently-used entries down to it at once.
pub fn set_source_cache_budget(bytes: usize) {
    BUDGET.store(bytes, Ordering::Relaxed);
    let mut cache = cache().lock().unwrap_or_else(|e| e.into_inner());
    while cache.bytes > bytes && !cache.entries.is_empty() {
        let entry = cache.entries.remove(0);
        cache.bytes = cache.bytes.saturating_sub(entry.bytes);
    }
    crate::metrics::set_source_bytes(cache.bytes);
}

/// Which cached raster a GPU route needs.
#[derive(Clone, Copy, PartialEq, Eq)]
#[cfg_attr(not(any(feature = "gpu", test)), allow(dead_code))]
pub(crate) enum RasterRoute {
    Type,
    SmartSource,
    SmartFiltered,
}

/// The exact straight-alpha RGBA the CPU blends for a proxy-less type layer, a
/// channel-less smart-object source, or a smart-filtered source (including the
/// smart-filter mask mix), cached by content.
#[cfg_attr(not(any(feature = "gpu", test)), allow(dead_code))]
pub(crate) fn composited_source(
    layer: &Layer,
    doc: &Document,
    route: RasterRoute,
    region: Option<PsdRect>,
) -> Option<CachedBuffer> {
    match route {
        RasterRoute::Type => {
            let type_tool = layer.type_tool().or_else(|| layer.fallback_type_tool())?;
            let buffer = text_raster(layer)?;
            // ponytail: the CPU text renderer is box-sized, so it builds the
            // full layer raster; the GPU upload clips it to the document.
            Some(CachedBuffer {
                rect: layer.rect,
                buffer,
                content: key::text_key(type_tool, layer.rect),
                retain: true,
            })
        }
        RasterRoute::SmartSource => {
            let so = layer.smart_object()?;
            let rect = layer.rect.clip_to(doc.width, doc.height)?;
            let mut hasher = DefaultHasher::new();
            key::embedded_key(so, doc).hash(&mut hasher);
            rect_key(layer.rect).hash(&mut hasher);
            rect_key(rect).hash(&mut hasher);
            doc.width.hash(&mut hasher);
            doc.height.hash(&mut hasher);
            let hash = hasher.finish();
            let buffer = cached_buffer(Kind::Composited, hash, || {
                crate::smart_source::render_smart_source(so, doc, layer.rect, rect)
            })?;
            Some(CachedBuffer {
                rect,
                buffer,
                content: hash,
                retain: true,
            })
        }
        RasterRoute::SmartFiltered => {
            let so = layer.smart_object()?;
            let filtered = filtered_source(layer, doc)?;
            let masked = crate::smart_filter::filter_mask_limits_coverage(so);
            if let Some(region) = region {
                let Some(rect) = filtered.rect.intersect(region) else {
                    return Some(CachedBuffer {
                        rect: PsdRect::default(),
                        buffer: Arc::new(PixelBuffer::new(0, 0, 4)),
                        content: 0,
                        retain: false,
                    });
                };
                if rect != filtered.rect {
                    let mut pixels = crop_buffer(&filtered.buffer, filtered.rect, rect)?;
                    if masked {
                        let base =
                            crate::smart_source::render_smart_source(so, doc, layer.rect, rect)?;
                        pixels = crate::smart_filter::mix_filter_mask(
                            &base,
                            pixels,
                            so,
                            [rect.left, rect.top],
                        );
                    }
                    return Some(CachedBuffer {
                        rect,
                        buffer: Arc::new(pixels),
                        content: 0,
                        retain: false,
                    });
                }
            }
            if !masked {
                return Some(filtered);
            }
            let mut hasher = DefaultHasher::new();
            filtered.content.hash(&mut hasher);
            if let Some(mask) = so.filter_mask.as_ref() {
                rect_key(mask.rect).hash(&mut hasher);
                mask.data.ident().hash(&mut hasher);
                mask.data.len().hash(&mut hasher);
            }
            so.filter_mask_enabled.hash(&mut hasher);
            so.filter_mask_extend_with_white.hash(&mut hasher);
            let hash = hasher.finish();
            let buffer = cached_buffer(Kind::Composited, hash, || {
                let base =
                    crate::smart_source::render_smart_source(so, doc, layer.rect, filtered.rect)?;
                Some(crate::smart_filter::mix_filter_mask(
                    &base,
                    (*filtered.buffer).clone(),
                    so,
                    [filtered.rect.left, filtered.rect.top],
                ))
            })?;
            Some(CachedBuffer {
                rect: filtered.rect,
                buffer,
                content: hash,
                retain: true,
            })
        }
    }
}

/// The type-layer raster at `layer.rect`, or `None` when nothing paints.
pub(crate) fn text_raster(layer: &Layer) -> Option<Arc<PixelBuffer>> {
    let type_tool = layer.type_tool().or_else(|| layer.fallback_type_tool())?;
    #[cfg(test)]
    crate::composite_plan::counters::note_source_lookup(layer);
    let width = layer.rect.width();
    let height = layer.rect.height();
    if width <= 0 || height <= 0 {
        return None;
    }
    let hash = key::text_key(type_tool, layer.rect);
    cached_buffer(Kind::Text, hash, || {
        crate::text_render::render_text_buffer(type_tool, width, height)
    })
}

/// The decoded effects descriptor for `layer`, eagerly caching a successful
/// decode by the authoritative block bytes.
pub(crate) fn decoded_effects(layer: &Layer) -> Arc<LayerEffects> {
    if crate::layer_effects::block::effects_block(layer).is_none()
        && layer.extra_block(b"lrFX").is_none()
    {
        return Arc::new(LayerEffects::default());
    }
    let hash = key::effect_digest(layer);
    match lookup(Key::new(Kind::Effects, hash), || {
        let _span = crate::metrics::phase("effect_decode", true);
        crate::metrics::count_effect_decode();
        Artifact::Effects(Arc::new(crate::layer_effects::decode_layer_effects(layer)))
    }) {
        Artifact::Effects(effects) => effects,
        Artifact::Missing => Arc::new(LayerEffects::default()),
        Artifact::Buffer(_) | Artifact::Passes(_) => {
            debug_assert!(false, "cache kind collision");
            Arc::new(LayerEffects::default())
        }
    }
}

/// The content key of `layer`'s whole-layer effect passes.
fn pass_key_hash(layer: &Layer, doc: &Document) -> u64 {
    pass_key_with(layer, doc, key::content_key(layer, doc))
}

/// The pass key over a given content key, so a block can key on its
/// footprint instead of the whole content.
fn pass_key_with(layer: &Layer, doc: &Document, content: u64) -> u64 {
    let mut hasher = DefaultHasher::new();
    content.hash(&mut hasher);
    key::effect_digest(layer).hash(&mut hasher);
    doc.global_light.angle.hash(&mut hasher);
    doc.global_light.altitude.hash(&mut hasher);
    hasher.finish()
}

/// The built pass groups for `layer`. Pattern-driven passes are rebuilt on
/// every call instead of cached.
#[cfg_attr(not(feature = "gpu"), allow(dead_code))]
pub(crate) fn effect_passes(
    layer: &Layer,
    doc: &Document,
    effects: &LayerEffects,
    region: Option<PsdRect>,
) -> Arc<LayerPasses> {
    let destructive = crate::layer_effects::is_destructive_adjustment(layer);
    effect_passes_with(layer, doc, effects, region, destructive, None)
}

/// The ready whole-layer pass for `key`, without building, waiting, or
/// inserting. A miss is an absent, empty, building, or non-pass slot.
fn ready_pass(key: Key) -> Option<Arc<LayerPasses>> {
    let cell = {
        let cache = cache().lock().unwrap_or_else(|e| e.into_inner());
        cache
            .entries
            .iter()
            .find(|entry| entry.key == key)
            .map(|entry| Arc::clone(&entry.cell))
    };
    let Some(cell) = cell else {
        crate::metrics::count_source_miss();
        return None;
    };
    let ready = {
        let state = cell.lock();
        match &*state {
            State::Ready(Artifact::Passes(passes)) => Some(Arc::clone(passes)),
            State::Empty | State::Building(_) | State::Ready(_) => None,
        }
    };
    match ready {
        Some(passes) => {
            crate::metrics::count_source_hit();
            let mut cache = cache().lock().unwrap_or_else(|e| e.into_inner());
            if let Some(i) = cache.entries.iter().position(|entry| entry.key == key) {
                cache.touch(i);
            }
            Some(passes)
        }
        None => {
            crate::metrics::count_source_miss();
            None
        }
    }
}

/// [`effect_passes`] when the caller already knows whether the layer is a
/// destructive adjustment, so it does not decode the adjustment again.
pub(crate) fn effect_passes_with(
    layer: &Layer,
    doc: &Document,
    effects: &LayerEffects,
    region: Option<PsdRect>,
    destructive: bool,
    fill: Option<&pictura_core::FillContent>,
) -> Arc<LayerPasses> {
    if crate::layer_effects::no_passes(layer, effects, destructive) {
        return Arc::new(LayerPasses::default());
    }
    #[cfg(test)]
    use crate::tests::effect_preparation::probe::{observe, Event};
    #[cfg(test)]
    observe(doc, Some(layer), Event::Lookup(region));
    let key = Key::new(Kind::Passes, moved::whole_pass_key(layer, doc, effects));
    let build = || {
        #[cfg(test)]
        observe(doc, Some(layer), Event::BuildStart(region));
        let passes = Arc::new(moved::tagged(
            crate::layer_effects::build_layer_passes(layer, doc, effects, region, fill),
            layer,
        ));
        #[cfg(test)]
        observe(doc, Some(layer), Event::BuildEnd);
        Artifact::Passes(passes)
    };
    // Pattern-driven passes read the document pattern library, which the key
    // does not cover, so they are rebuilt rather than probed or retained.
    if crate::layer_effects::reads_pattern(layer, effects) {
        let passes = match build() {
            Artifact::Passes(passes) => passes,
            Artifact::Missing | Artifact::Buffer(_) | Artifact::Effects(_) => {
                Arc::new(LayerPasses::default())
            }
        };
        #[cfg(test)]
        observe(
            doc,
            Some(layer),
            Event::Ready(Arc::as_ptr(&passes) as usize),
        );
        return passes;
    }
    if blocks::wants_blocks(layer, doc, effects) {
        let passes = blocks::block_passes(layer, doc, effects, region, fill);
        #[cfg(test)]
        observe(
            doc,
            Some(layer),
            Event::Ready(Arc::as_ptr(&passes) as usize),
        );
        return passes;
    }
    // A short region replays the retained whole-layer pass when one is ready.
    // On a miss it builds transient passes: retaining a region pass would let
    // a stroke's ever-changing rectangles evict other layers' sources, and
    // waiting for a whole-layer build would make a small region pay for it.
    let passes = if region.is_some() {
        match ready_pass(key) {
            Some(passes) => moved::placed(passes, key::origin(layer)),
            None => match build() {
                Artifact::Passes(passes) => passes,
                Artifact::Missing | Artifact::Buffer(_) | Artifact::Effects(_) => {
                    Arc::new(LayerPasses::default())
                }
            },
        }
    } else {
        match lookup(key, build) {
            Artifact::Passes(passes) => moved::placed(passes, key::origin(layer)),
            Artifact::Missing | Artifact::Buffer(_) | Artifact::Effects(_) => {
                Arc::new(LayerPasses::default())
            }
        }
    };
    #[cfg(test)]
    observe(
        doc,
        Some(layer),
        Event::Ready(Arc::as_ptr(&passes) as usize),
    );
    passes
}

#[cfg(test)]
pub(crate) struct TestBudget(usize);

#[cfg(test)]
impl TestBudget {
    pub(crate) fn new(bytes: usize) -> Self {
        Self(BUDGET.swap(bytes, Ordering::Relaxed))
    }
}

#[cfg(test)]
impl Drop for TestBudget {
    fn drop(&mut self) {
        BUDGET.store(self.0, Ordering::Relaxed);
        purge_source_cache();
    }
}

fn rect_key(rect: PsdRect) -> [i32; 4] {
    [rect.left, rect.top, rect.right, rect.bottom]
}

#[cfg(test)]
fn cache_len() -> usize {
    cache()
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .entries
        .len()
}

#[cfg(test)]
fn cache_has_key(key: Key) -> bool {
    cache()
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .entries
        .iter()
        .any(|entry| entry.key == key)
}

/// Pass-cache entries for one layer's content key, so a test that asserts a
/// single pass is not racing every other test that builds a styled layer.
#[cfg(test)]
fn pass_builds() -> &'static Mutex<std::collections::HashMap<u64, usize>> {
    static BUILDS: OnceLock<Mutex<std::collections::HashMap<u64, usize>>> = OnceLock::new();
    BUILDS.get_or_init(|| Mutex::new(std::collections::HashMap::new()))
}

/// Test-only: count one built pass group, cached or transient, by content key.
#[cfg(test)]
pub(crate) fn note_pass_build(layer: &Layer, doc: &Document) {
    let mut builds = pass_builds().lock().unwrap_or_else(|e| e.into_inner());
    *builds.entry(pass_key_hash(layer, doc)).or_insert(0) += 1;
}

/// How many times `layer`'s whole-layer pass was actually built, so a test
/// that asserts one build is not racing every other cache test's purge.
#[cfg(test)]
pub(crate) fn pass_build_count(layer: &Layer, doc: &Document) -> usize {
    pass_builds()
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .get(&pass_key_hash(layer, doc))
        .copied()
        .unwrap_or(0)
}

#[cfg(test)]
pub(crate) fn pass_cache_len() -> usize {
    cache_kind_count(Kind::Passes)
}

#[cfg(test)]
fn cache_kind_count(kind: Kind) -> usize {
    cache()
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .entries
        .iter()
        .filter(|entry| entry.key.kind == kind)
        .count()
}

#[cfg(test)]
fn set_budget_for_test(bytes: usize) {
    BUDGET.store(bytes, Ordering::Relaxed);
}

#[cfg(test)]
fn restore_budget_for_test() {
    BUDGET.store(DEFAULT_BUDGET, Ordering::Relaxed);
}
