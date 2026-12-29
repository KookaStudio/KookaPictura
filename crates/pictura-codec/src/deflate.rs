//! Keep save bytes stable even when another crate enables flate2/zlib-rs.
//! Use the same streaming miniz settings as the original flate2 Rust backend.

use std::io::{self, Write};

use miniz_oxide::deflate::{core::CompressorOxide, stream::deflate};
use miniz_oxide::{DataFormat, MZFlush, MZStatus};

pub(crate) struct ZlibEncoder<W> {
    state: Box<CompressorOxide>,
    buffer: Box<[u8]>,
    sink: W,
}

impl<W: Write> ZlibEncoder<W> {
    pub(crate) fn new(sink: W, level: flate2::Compression) -> Self {
        let mut state = Box::<CompressorOxide>::default();
        state.set_format_and_level(DataFormat::Zlib, level.level() as u8);
        Self {
            state,
            buffer: vec![0; 32 * 1024].into_boxed_slice(),
            sink,
        }
    }

    pub(crate) fn get_mut(&mut self) -> &mut W {
        &mut self.sink
    }

    pub(crate) fn write_all(&mut self, input: &[u8]) -> io::Result<()> {
        self.encode(input, MZFlush::None)
    }

    pub(crate) fn try_finish(&mut self) -> io::Result<()> {
        self.encode(&[], MZFlush::Finish)
    }

    pub(crate) fn finish(mut self) -> io::Result<W> {
        self.try_finish()?;
        Ok(self.sink)
    }

    fn encode(&mut self, mut input: &[u8], flush: MZFlush) -> io::Result<()> {
        while !input.is_empty() || flush == MZFlush::Finish {
            let result = deflate(&mut self.state, input, &mut self.buffer, flush);
            let status = result
                .status
                .map_err(|_| io::Error::other("deflate failed"))?;
            self.sink.write_all(&self.buffer[..result.bytes_written])?;
            input = &input[result.bytes_consumed..];
            if status == MZStatus::StreamEnd {
                break;
            }
        }
        Ok(())
    }
}

#[test]
fn streaming_deflate_preserves_bytes_and_errors() {
    let mut seed = 42u32;
    let input: Vec<u8> = (0..200_000)
        .map(|_| {
            seed = seed.wrapping_mul(1664525).wrapping_add(1013904223);
            (seed >> 24) as u8
        })
        .collect();
    let mut encoder = ZlibEncoder::new(Vec::new(), flate2::Compression::default());
    for chunk in input.chunks(7111) {
        encoder.write_all(chunk).unwrap();
    }
    assert_eq!(
        encoder.finish().unwrap(),
        miniz_oxide::deflate::compress_to_vec_zlib(&input, 6)
    );

    let encoder = ZlibEncoder::new(&mut [][..], flate2::Compression::default());
    assert_eq!(
        encoder.finish().unwrap_err().kind(),
        io::ErrorKind::WriteZero
    );
}
