//! Save Mesh / Load Mesh. Adobe's `.msh` layout is unpublished, so this is
//! Pictura's own format: a 32-byte little-endian header (magic, version, layer
//! width and height, layer pixels per node, columns, rows) and one `(dx, dy)`
//! `f32` pair per node, row-major. The freeze mask and the processing
//! rectangle are the dialog's and are not stored.

use std::io::{self, BufReader, BufWriter, ErrorKind, Read, Write};

use super::{auto_cell, LiquifyMesh, Nodes, LIQUIFY_MAX_BRUSH};

const MAGIC: [u8; 8] = *b"KPLQMESH";
const VERSION: u32 = 1;
const HEADER: usize = 32;
/// The largest PSB side.
const MAX_SIDE: u32 = 300_000;

/// Why a mesh file was refused.
#[derive(Debug)]
pub enum LiquifyMeshFileError {
    Io(io::Error),
    /// No Pictura signature: another program's mesh, or not a mesh at all.
    NotAMesh,
    /// Written by a newer version of the format.
    NewerVersion,
    /// The header, the length, or an offset is impossible.
    Damaged,
}

impl LiquifyMesh {
    /// Write the distortion for [`LiquifyMesh::read_file`].
    pub fn write_file(&self, out: &mut impl Write) -> io::Result<()> {
        let mut out = BufWriter::new(out);
        out.write_all(&MAGIC)?;
        for field in [
            VERSION,
            self.width,
            self.height,
            self.cell as u32,
            self.cols as u32,
            self.rows as u32,
        ] {
            out.write_all(&field.to_le_bytes())?;
        }
        for d in self.d.iter() {
            out.write_all(&d[0].to_le_bytes())?;
            out.write_all(&d[1].to_le_bytes())?;
        }
        out.flush()
    }

    /// Read a mesh file `len` bytes long. The header is checked against `len`
    /// before the nodes are allocated.
    pub fn read_file(input: impl Read, len: u64) -> Result<Self, LiquifyMeshFileError> {
        use LiquifyMeshFileError::{Damaged, NewerVersion, NotAMesh};
        let mut input = BufReader::new(input);
        let mut magic = [0u8; 8];
        read(&mut input, &mut magic, NotAMesh)?;
        if magic != MAGIC {
            return Err(NotAMesh);
        }
        let mut fields = [0u32; 6];
        for (i, field) in fields.iter_mut().enumerate() {
            let mut bytes = [0u8; 4];
            read(&mut input, &mut bytes, Damaged)?;
            *field = u32::from_le_bytes(bytes);
            if i == 0 && *field > VERSION {
                return Err(NewerVersion);
            }
        }
        let [version, width, height, cell, cols, rows] = fields;
        let side = 1..=MAX_SIDE;
        if version != VERSION
            || !side.contains(&width)
            || !side.contains(&height)
            // `scaled_to` copies the nodes of a same-sized mesh as they are.
            || cell != auto_cell(width, height) as u32
            || cols != width.div_ceil(cell) + 2
            || rows != height.div_ceil(cell) + 2
        {
            return Err(Damaged);
        }
        let nodes = u64::from(cols) * u64::from(rows);
        if len != HEADER as u64 + nodes * 8 {
            return Err(Damaged);
        }
        let nodes = usize::try_from(nodes).map_err(|_| Damaged)?;
        // A stroke reads at most a dab's reach past the layer, so no real
        // offset is longer; a longer one would swamp the mesh tracer.
        let limit = (f64::from(width) + f64::from(height) + 2.0 * LIQUIFY_MAX_BRUSH) as f32;
        let mut d = Nodes::filled(nodes, [0.0f32; 2]);
        for node in d.iter_mut() {
            for offset in node {
                let mut bytes = [0u8; 4];
                read(&mut input, &mut bytes, Damaged)?;
                *offset = f32::from_le_bytes(bytes);
                if !offset.is_finite() || offset.abs() > limit {
                    return Err(Damaged);
                }
            }
        }
        Ok(Self {
            width,
            height,
            cell: f64::from(cell),
            cols: cols as usize,
            rows: rows as usize,
            d,
            freeze: Nodes::filled(nodes, 0.0),
            clip: None,
        })
    }
}

fn read(
    input: &mut impl Read,
    out: &mut [u8],
    short: LiquifyMeshFileError,
) -> Result<(), LiquifyMeshFileError> {
    input.read_exact(out).map_err(|e| match e.kind() {
        ErrorKind::UnexpectedEof => short,
        _ => LiquifyMeshFileError::Io(e),
    })
}
