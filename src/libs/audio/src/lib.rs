//! Full-duplex implicit feedback for the desktop Fast Track Ultra.
#![forbid(unsafe_code)]

pub const FRAME_BYTES: usize = 8 * 3;
pub const BLOCK_MS: u32 = 2;
pub const OUTPUT_LEAD_MS: u32 = 4;
pub const PACKETS: usize = BLOCK_MS as usize * 8;
pub const STRIDE: usize = 312;
pub const CAPACITY: usize = PACKETS * STRIDE;

/// libusbK uses the next offset (or total payload size) to size each OUT packet.
#[repr(C)]
#[derive(Clone, Copy, Default, Debug, PartialEq, Eq)]
pub struct Packet {
    pub offset: u32,
    pub actual_length: u16,
    pub status: u16,
}

#[derive(Debug, PartialEq, Eq)]
pub struct InvalidPacket(pub usize);

/// Validate the entire 0x81 block before publishing any 0x01 offsets.
/// Capture uses fixed slots. Playback and the host callback use packed PCM.
pub fn prepare_block(
    input: &[Packet; PACKETS],
    capture: &[u8; CAPACITY],
    output: &mut [Packet; PACKETS],
    pcm: &mut [u8; CAPACITY],
) -> Result<usize, InvalidPacket> {
    for (i, packet) in input.iter().enumerate() {
        let bytes = usize::from(packet.actual_length);
        if packet.status != 0
            || packet.offset as usize != i * STRIDE
            || bytes == 0
            || bytes > STRIDE
            || !bytes.is_multiple_of(FRAME_BYTES)
        {
            return Err(InvalidPacket(i));
        }
    }

    let mut cursor = 0;
    for (i, packet) in input.iter().enumerate() {
        let start = packet.offset as usize;
        let bytes = usize::from(packet.actual_length);
        output[i] = Packet {
            offset: cursor as u32,
            ..Packet::default()
        };
        pcm[cursor..cursor + bytes].copy_from_slice(&capture[start..start + bytes]);
        cursor += bytes;
    }
    Ok(cursor)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn packets() -> [Packet; PACKETS] {
        std::array::from_fn(|i| Packet {
            offset: (i * STRIDE) as u32,
            actual_length: (6 * FRAME_BYTES) as u16,
            status: 0,
        })
    }

    #[test]
    fn nominal_block_is_96_frames() {
        let mut out = [Packet::default(); PACKETS];
        let size = prepare_block(&packets(), &[0; CAPACITY], &mut out, &mut [0; CAPACITY]).unwrap();
        assert_eq!(size, 96 * FRAME_BYTES);
        assert_eq!(out[15].offset, 15 * 144);
    }

    #[test]
    fn packet_lengths_follow_capture_including_the_last_packet() {
        let mut input = packets();
        let mut capture = [0xff; CAPACITY];
        let mut pcm = [0; CAPACITY];
        let mut out = [Packet::default(); PACKETS];
        let mut expected = Vec::new();
        for (i, packet) in input.iter_mut().enumerate() {
            let bytes = [120, 144, 168][i % 3];
            packet.actual_length = bytes as u16;
            capture[i * STRIDE..i * STRIDE + bytes].fill(i as u8);
            expected.extend(std::iter::repeat_n(i as u8, bytes));
        }
        let size = prepare_block(&input, &capture, &mut out, &mut pcm).unwrap();
        assert_eq!(size, 95 * FRAME_BYTES);
        assert_eq!(&pcm[..size], expected);
        for (i, packet) in out.iter().enumerate() {
            let end = out.get(i + 1).map_or(size, |next| next.offset as usize);
            assert_eq!(
                end - packet.offset as usize,
                input[i].actual_length as usize
            );
        }
    }

    #[test]
    fn invalid_feedback_never_publishes_a_partial_block() {
        for (offset, length, status) in [
            (0, 0, 0),
            (0, 143, 0),
            (0, 336, 0),
            (0, 144, 1),
            (1, 144, 0),
        ] {
            let mut input = packets();
            let last = &mut input[PACKETS - 1];
            last.offset += offset;
            last.actual_length = length;
            last.status = status;
            let mut out = [Packet::default(); PACKETS];
            let mut pcm = [1; CAPACITY];
            assert_eq!(
                prepare_block(&input, &[0; CAPACITY], &mut out, &mut pcm),
                Err(InvalidPacket(PACKETS - 1))
            );
            assert_eq!(out, [Packet::default(); PACKETS]);
            assert_eq!(pcm, [1; CAPACITY]);
        }
    }
}
