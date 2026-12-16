# Tasks

## 1. Tools and table
- [x] 1.1 `fit-camera-jpeg-matrices.py` reads colour-data versions 7 and 9 (Daylight at 83) and version 10 at 1273 / 1275 words (Daylight at 103); regional names for the 550D, 1200D and 1100D
- [x] 1.2 `gen-camera-matrices.py` lists the EOS 7D as a proxy of the 600D
- [x] 1.3 Fit the 550D, 60D and 1200D samples; regenerate the tables
- [x] 1.4 Fit the owner's 1100D sample (fails); reject the ill-conditioned Rebel T3 fit by review; regenerate the tables

## 2. Tests
- [x] 2.1 `raw_camera_matrices.rs`: the 7D proxy, the 18 MP bodies' rows, every CR2 camera-JPEG matrix keeps white, 60D and 7D CR2s decode, the 1100D stays colourless
- [x] 2.2 `fit-camera-jpeg-matrices.py --self-check`: versions 7, 9 and 10 (1273 / 1275 words) place their presets; version 10 at another length reads none

## 3. Close
- [x] 3.1 Corpus check on the real CR2s (550D, 60D, 1200D, Rebel T5 decode at 4600–5300 K; 1100D refused; 7D sRAW unreadable)
- [x] 3.2 Follow-up issues: EOS 1100D colour (#1874), sRAW / mRAW decode (#1875)
- [x] 3.3 ROADMAP, PARITY, PROVENANCE
- [x] 3.4 Archive the change
