//! Row-run connected components for measurement coverage.

pub(super) const COMPONENT_BUDGET: usize = 4096;
pub(super) const WORKING_COMPONENT_BUDGET: usize = 4 * COMPONENT_BUDGET;

#[derive(Clone, Copy)]
struct Run {
    start: usize,
    end: usize,
    component: usize,
}

struct Component {
    parent: usize,
    order: usize,
    stats: Option<Region>,
}

pub(super) struct SelectionScan {
    previous: Vec<Run>,
    components: Vec<Component>,
    reusable: Vec<usize>,
    merged_this_row: Vec<usize>,
    next_order: usize,
    gray: bool,
    channels: usize,
}

pub(super) type Histogram = Box<[[u64; 256]]>;

pub(super) struct Region {
    left: usize,
    right: usize,
    top: usize,
    bottom: usize,
    pixels: u64,
    weighted_pixels: u64,
    perimeter: u64,
    gray: Option<Box<[u64; 256]>>,
    pub histogram: Option<Histogram>,
}

pub(super) struct Gray {
    pub mean: f64,
    pub median: f64,
    pub min: f64,
    pub max: f64,
}

impl Region {
    fn new(gray: bool, channels: usize) -> Self {
        Self {
            left: usize::MAX,
            right: 0,
            top: usize::MAX,
            bottom: 0,
            pixels: 0,
            weighted_pixels: 0,
            perimeter: 0,
            gray: gray.then(|| Box::new([0; 256])),
            histogram: (channels > 0).then(|| vec![[0; 256]; channels].into_boxed_slice()),
        }
    }

    fn include(&mut self, run: Run, row: usize, shared: usize, coverage: &[u8]) {
        let count = run.end - run.start;
        self.left = self.left.min(run.start);
        self.right = self.right.max(run.end);
        self.top = self.top.min(row);
        self.bottom = self.bottom.max(row + 1);
        self.pixels += count as u64;
        self.perimeter += (2 * count + 2 - 2 * shared) as u64;
        self.weighted_pixels += coverage[run.start..run.end]
            .iter()
            .map(|&coverage| u64::from(coverage))
            .sum::<u64>();
    }

    fn add_sample(&mut self, rgb: [u8; 3], coverage: u8) {
        let [r, g, b] = rgb.map(usize::from);
        let gray = (2126 * r + 7152 * g + 722 * b + 5000) / 10000;
        if let Some(bins) = &mut self.gray {
            bins[gray] += u64::from(coverage);
        }
        if let Some(channels) = &mut self.histogram {
            if channels.len() == 1 {
                channels[0][gray] += 1;
            } else {
                for (bins, bin) in channels.iter_mut().zip([r, g, b]) {
                    bins[bin] += 1;
                }
            }
        }
    }

    fn merge(&mut self, other: &Self) {
        self.left = self.left.min(other.left);
        self.right = self.right.max(other.right);
        self.top = self.top.min(other.top);
        self.bottom = self.bottom.max(other.bottom);
        self.pixels += other.pixels;
        self.weighted_pixels += other.weighted_pixels;
        self.perimeter += other.perimeter;
        if let Some((a, b)) = self.gray.as_deref_mut().zip(other.gray.as_deref()) {
            for (dst, src) in a.iter_mut().zip(b) {
                *dst += *src;
            }
        }
        if let Some((a, b)) = self
            .histogram
            .as_deref_mut()
            .zip(other.histogram.as_deref())
        {
            for (dst, src) in a.iter_mut().zip(b) {
                for (dst, src) in dst.iter_mut().zip(src) {
                    *dst += *src;
                }
            }
        }
    }

    pub fn area(&self) -> f64 {
        self.weighted_pixels as f64 / 255.0
    }

    pub fn perimeter(&self) -> f64 {
        self.perimeter as f64
    }

    pub fn width(&self) -> f64 {
        self.right.saturating_sub(self.left) as f64
    }

    pub fn height(&self) -> f64 {
        self.bottom.saturating_sub(self.top) as f64
    }

    pub fn circularity(&self) -> Option<f64> {
        (self.pixels >= 2 && self.perimeter > 0)
            .then(|| 4.0 * std::f64::consts::PI * self.area() / self.perimeter().powi(2))
    }

    pub fn gray(&self, scale: f64) -> Option<Gray> {
        let bins = self.gray.as_deref()?;
        let min = bins.iter().position(|&n| n > 0)?;
        let max = bins.iter().rposition(|&n| n > 0)?;
        let sum: u64 = bins.iter().enumerate().map(|(i, n)| i as u64 * n).sum();
        let mut count = 0;
        let median = bins.iter().position(|n| {
            count += n;
            count >= self.weighted_pixels.div_ceil(2)
        })?;
        Some(Gray {
            mean: sum as f64 / self.weighted_pixels as f64 * scale,
            median: median as f64 * scale,
            min: min as f64 * scale,
            max: max as f64 * scale,
        })
    }
}

impl SelectionScan {
    pub fn new(gray: bool, channels: usize) -> Self {
        Self {
            previous: Vec::new(),
            components: Vec::new(),
            reusable: Vec::new(),
            merged_this_row: Vec::new(),
            next_order: 0,
            gray,
            channels,
        }
    }

    fn root(&mut self, mut component: usize) -> usize {
        while self.components[component].parent != component {
            let parent = self.components[component].parent;
            self.components[component].parent = self.components[parent].parent;
            component = parent;
        }
        component
    }

    fn join(&mut self, a: usize, b: usize) -> usize {
        let a = self.root(a);
        let b = self.root(b);
        if a == b {
            return a;
        }
        let (first, later) = if self.components[a].order < self.components[b].order {
            (a, b)
        } else {
            (b, a)
        };
        let other = self.components[later].stats.take().expect("component root");
        self.components[later].parent = first;
        self.components[first]
            .stats
            .as_mut()
            .expect("component root")
            .merge(&other);
        self.merged_this_row.push(later);
        first
    }

    fn start_component(&mut self) -> Option<usize> {
        let reusable = self.reusable.pop();
        let index = reusable.unwrap_or(self.components.len());
        if index >= WORKING_COMPONENT_BUDGET {
            return None;
        }
        let component = Component {
            parent: index,
            order: self.next_order,
            stats: Some(Region::new(self.gray, self.channels)),
        };
        self.next_order += 1;
        if reusable.is_some() {
            self.components[index] = component;
        } else {
            self.components.push(component);
        }
        Some(index)
    }

    pub fn row(
        &mut self,
        y: usize,
        coverage: &[u8],
        picture: Option<(&[u8], usize, usize)>,
    ) -> Option<()> {
        let mut current = Vec::new();
        let mut x = 0;
        let mut first_above = 0;
        while x < coverage.len() {
            if coverage[x] == 0 {
                x += 1;
                continue;
            }
            let start = x;
            while x < coverage.len() && coverage[x] > 0 {
                x += 1;
            }
            while self
                .previous
                .get(first_above)
                .is_some_and(|run| run.end <= start)
            {
                first_above += 1;
            }
            let mut shared = 0;
            let mut component = None;
            let mut above_index = first_above;
            while let Some(above) = self.previous.get(above_index).copied() {
                if above.start >= x {
                    break;
                }
                shared += above.end.min(x) - above.start.max(start);
                component = Some(match component {
                    Some(component) => self.join(component, above.component),
                    None => self.root(above.component),
                });
                above_index += 1;
            }
            let component = match component {
                Some(component) => component,
                None => self.start_component()?,
            };
            let run = Run {
                start,
                end: x,
                component,
            };
            let stats = self.components[component]
                .stats
                .as_mut()
                .expect("component root");
            stats.include(run, y, shared, coverage);
            if let Some((pixels, plane, row_start)) = picture {
                for (offset, &coverage) in coverage[start..x].iter().enumerate() {
                    let sample = row_start + start + offset;
                    let rgb = [sample, plane + sample, 2 * plane + sample].map(|i| pixels[i]);
                    stats.add_sample(rgb, coverage);
                }
            }
            current.push(run);
        }
        // A merged slot can be reused once neither scanline references it.
        for run in &mut current {
            run.component = self.root(run.component);
        }
        self.previous = current;
        self.reusable.append(&mut self.merged_this_row);
        Some(())
    }

    pub fn finish(self) -> Option<(Region, Vec<Region>)> {
        let mut summary = Region::new(self.gray, self.channels);
        let mut ordered: Vec<_> = self
            .components
            .into_iter()
            .filter_map(|component| component.stats.map(|stats| (component.order, stats)))
            .collect();
        if ordered.len() > COMPONENT_BUDGET {
            return None;
        }
        ordered.sort_unstable_by_key(|(order, _)| *order);
        let parts: Vec<_> = ordered
            .into_iter()
            .map(|(_, region)| {
                summary.merge(&region);
                region
            })
            .collect();
        Some((summary, parts))
    }
}
