//! An FT6336U capacitive touch controller on I2C, written as a virtual part.
//!
//! It answers at 0x38 with the FT5x06 register layout the Freenove library
//! reads: TD_STATUS at 0x02 (touch count), then touch 1 at 0x03 to 0x06 (event
//! flag and X high, X low, touch ID and Y high, Y low). Chip, firmware and
//! vendor IDs are at 0xA3, 0xA6 and 0xA8; the chip ID value is a guess the
//! board must confirm. The INT pin is driven low while a finger is down, as the
//! chip does. Coordinates are the raw controller frame, 12 bits each.
//!
//! Interactions: `touch:X,Y` puts a finger down at raw X and Y, `release` lifts
//! it. Only one touch point is modelled.

use esp_part::prelude::*;

const SCL: &str = "SCL";
const SDA: &str = "SDA";
const INT: &str = "INT";

const ADDR: u32 = 0x38;
const TD_STATUS: u8 = 0x02;
const P1_XH: u8 = 0x03;
const CHIP_ID: u8 = 0xA3;
const VENDOR_ID: u8 = 0xA8;

struct Ft6336u {
    scl: Option<u32>,
    sda: Option<u32>,
    int: Option<u32>,
    /// The raw point under the finger, while it is down.
    touch: Option<(u16, u16)>,
    /// The register the next read starts at, and what writes stored.
    pointer: u8,
    regs: [u8; 256],
    /// Whether INT is high, the level the part last drove (or rests at).
    int_high: bool,
}

impl Default for Ft6336u {
    fn default() -> Self {
        let mut regs = [0; 256];
        regs[usize::from(CHIP_ID)] = 0x64;
        regs[usize::from(VENDOR_ID)] = 0x11;
        Self {
            scl: None,
            sda: None,
            int: None,
            touch: None,
            pointer: 0,
            regs,
            int_high: true,
        }
    }
}

impl Ft6336u {
    /// One register as the chip answers it now.
    fn read(&self, reg: u8) -> u8 {
        let (x, y) = self.touch.unwrap_or((0, 0));
        match reg {
            TD_STATUS => u8::from(self.touch.is_some()),
            P1_XH => (if self.touch.is_some() { 0x80 } else { 0x40 }) | (x >> 8) as u8 & 0x0F,
            0x04 => x as u8,
            0x05 => (y >> 8) as u8 & 0x0F,
            0x06 => y as u8,
            _ => self.regs[usize::from(reg)],
        }
    }
}

impl Device for Ft6336u {
    const NAME: &'static str = "ft6336u";
    const ON_BUS: bool = true;

    fn configure(&mut self, config: &PartConfig) {
        self.scl = config.pins.get(SCL).copied();
        self.sda = config.pins.get(SDA).copied();
        self.int = config.pins.get(INT).copied();
    }

    fn claims(&self) -> Vec<Claim> {
        let i2c = I2cClaim {
            addr: ADDR,
            scl_pin: self.scl,
            sda_pin: self.sda,
        };
        let mut claims = vec![Claim {
            what: Some(claim::What::I2c(i2c)),
        }];
        claims.extend(self.int.and_then(drives_pin));
        claims
    }

    /// `write` sets the register pointer (and stores any further bytes); a read
    /// then returns registers from the pointer on, which moves with it.
    fn on_bus(&mut self, request: &BusRequest) -> Option<BusReply> {
        let (correlation_id, op) = (request.correlation_id, BusOp::I2c as i32);
        let mut reply = BusReply {
            correlation_id,
            op,
            ..Default::default()
        };
        let Some(bus_request::Op::I2c(i2c)) = &request.op else {
            return Some(reply);
        };
        if i2c.addr != ADDR {
            return Some(reply);
        }
        reply.ack = true;
        if let Some((&reg, rest)) = i2c.write.split_first() {
            self.pointer = reg;
            for (i, &v) in rest.iter().enumerate() {
                self.regs[usize::from(reg).wrapping_add(i) & 0xFF] = v;
            }
        }
        if i2c.read_len > 0 {
            reply.data = (0..i2c.read_len)
                .map(|i| self.read(self.pointer.wrapping_add(i as u8)))
                .collect();
            self.pointer = self.pointer.wrapping_add(i2c.read_len as u8);
        }
        Some(reply)
    }

    /// INT follows the finger: low while it is down, high once it lifts.
    fn poll(&mut self, now_ns: u64) -> Option<EmulatorMessage> {
        let high = self.touch.is_none();
        let pin = self.int.filter(|_| high != self.int_high)?;
        self.int_high = high;
        Some(drive(pin, high, now_ns))
    }

    fn on_input(&mut self, name: &str) {
        if name == "release" {
            self.touch = None;
        } else if let Some((x, y)) = name.strip_prefix("touch:").and_then(|p| p.split_once(',')) {
            if let (Ok(x), Ok(y)) = (x.parse::<u16>(), y.parse::<u16>()) {
                self.touch = Some((x.min(0x0FFF), y.min(0x0FFF)));
            }
        }
    }

    fn state(&self) -> Option<State> {
        let (x, y) = self.touch.unwrap_or((0, 0));
        Some(
            State::new()
                .set("touched", self.touch.is_some())
                .set("x", x)
                .set("y", y),
        )
    }
}

esp_part::export_part!(Ft6336u);

#[cfg(test)]
mod tests {
    use super::*;

    fn touch_chip() -> Ft6336u {
        let mut t = Ft6336u::default();
        let pins = [(SCL, 15), (SDA, 16), (INT, 17)];
        t.configure(&PartConfig {
            pins: pins.iter().map(|(n, p)| (n.to_string(), *p)).collect(),
            ..Default::default()
        });
        t
    }

    fn read_regs(t: &mut Ft6336u, reg: u8, len: u32) -> Vec<u8> {
        let i2c = I2cTransaction {
            addr: ADDR,
            write: vec![reg],
            read_len: len,
            ..Default::default()
        };
        let request = BusRequest {
            op: Some(bus_request::Op::I2c(i2c)),
            ..Default::default()
        };
        t.on_bus(&request).unwrap().data
    }

    #[test]
    fn a_finger_reads_back_in_the_layout_the_library_decodes() {
        let mut t = touch_chip();
        t.on_input("touch:291,69");
        assert_eq!(
            read_regs(&mut t, TD_STATUS, 5),
            [1, 0x80 | 0x01, 0x23, 0x00, 0x45]
        );
        t.on_input("release");
        assert_eq!(read_regs(&mut t, TD_STATUS, 1), [0]);
    }

    #[test]
    fn int_is_low_while_touched_and_high_after() {
        let mut t = touch_chip();
        assert!(t.poll(0).is_none(), "resting high, nothing to say");
        t.on_input("touch:10,20");
        assert!(t.poll(1).is_some(), "INT goes low");
        assert!(t.poll(2).is_none());
        t.on_input("release");
        assert!(t.poll(3).is_some(), "INT goes high again");
    }

    #[test]
    fn a_write_is_acknowledged_so_the_driver_goes_on_to_read() {
        let mut t = touch_chip();
        let write = I2cTransaction {
            addr: ADDR,
            write: vec![0x00, 0x00],
            ..Default::default()
        };
        let request = BusRequest {
            op: Some(bus_request::Op::I2c(write)),
            ..Default::default()
        };
        assert!(t.on_bus(&request).unwrap().ack);
    }

    #[test]
    fn chip_and_vendor_ids_are_readable() {
        let mut t = touch_chip();
        assert_eq!(read_regs(&mut t, CHIP_ID, 1), [0x64]);
        assert_eq!(read_regs(&mut t, VENDOR_ID, 1), [0x11]);
        assert_eq!(read_regs(&mut t, 0xA6, 1), [0]);
    }
}
