//! An ST7796 colour panel on SPI, written as a virtual part that draws.
//!
//! The firmware writes commands with D/C low and their parameters or pixels
//! with D/C high. Each SPI transfer carries the level of every pin as it was
//! clocked (`pin_levels`), so D/C is read per transfer. The window (CASET,
//! RASET) and the cursor are in screen coordinates, 480 x 320 landscape, as
//! LovyanGFX addresses the panel after MADCTL 0x6C. MADCTL MX, MY and MV are
//! stored but not applied, so the picture is the firmware's own addressing.
//! Pixels are RGB565 or RGB666, big-endian on the wire, as the controller takes
//! them.
//!
//! The panel behaves like the one on the Freenove FNK0104S, going by its
//! manufacturer's setup: colours show as sent with the MADCTL BGR bit set and
//! display inversion on. Without the bit red and blue are swapped; with
//! inversion off the picture is inverted. Not yet checked against the board.
//!
//! The backlight pin is read as PWM, so the firmware's LEDC output shows up as
//! a percentage in `state()`. The picture does not dim; only `state` changes.

use esp_part::prelude::*;

const CS: &str = "CS";
const SCK: &str = "SCK";
const MOSI: &str = "MOSI";
const DC: &str = "DC";
const BL: &str = "BL";

const WIDTH: usize = 480;
const HEIGHT: usize = 320;
/// What `render` hands out before the rows: first row, row count, width and
/// height, each 16 bits, little-endian.
const HEADER: usize = 8;

const SWRESET: u8 = 0x01;
const SLPIN: u8 = 0x10;
const SLPOUT: u8 = 0x11;
const INVOFF: u8 = 0x20;
const INVON: u8 = 0x21;
const DISPOFF: u8 = 0x28;
const DISPON: u8 = 0x29;
const CASET: u8 = 0x2A;
const RASET: u8 = 0x2B;
const RAMWR: u8 = 0x2C;
const RAMWRC: u8 = 0x3C;
const MADCTL: u8 = 0x36;
const COLMOD: u8 = 0x3A;
const BGR: u8 = 0x08;

struct St7796 {
    cs: Option<u32>,
    sck: Option<u32>,
    mosi: Option<u32>,
    dc: Option<u32>,
    bl: Option<u32>,
    /// RGBA as the firmware sent it, rows top to bottom.
    fb: Vec<u8>,
    /// The command under way and its parameters so far.
    cmd: Option<u8>,
    args: Vec<u8>,
    /// The window (CASET, RASET), first and last, inclusive, and the cursor.
    cols: (usize, usize),
    rows: (usize, usize),
    x: usize,
    y: usize,
    /// Bytes a pixel (COLMOD): 2 for RGB565, 3 for RGB666.
    bpp: usize,
    madctl: u8,
    /// A pixel's first bytes, when a transfer ended inside it.
    part: Vec<u8>,
    on: bool,
    asleep: bool,
    inverted: bool,
    /// The backlight PWM: period and high time in nanoseconds, while it runs.
    pwm: Option<(u64, u64)>,
    dirty: bool,
    out: Vec<u8>,
}

impl Default for St7796 {
    fn default() -> Self {
        Self {
            cs: None,
            sck: None,
            mosi: None,
            dc: None,
            bl: None,
            fb: vec![0; WIDTH * HEIGHT * 4],
            cmd: None,
            args: Vec::new(),
            cols: (0, WIDTH - 1),
            rows: (0, HEIGHT - 1),
            x: 0,
            y: 0,
            bpp: 2,
            madctl: 0,
            part: Vec::new(),
            on: false,
            asleep: true,
            inverted: false,
            pwm: None,
            dirty: true,
            out: Vec::new(),
        }
    }
}

impl Device for St7796 {
    const NAME: &'static str = "st7796";
    const ON_BUS: bool = true;
    const ON_MESSAGE: bool = true;

    fn configure(&mut self, config: &PartConfig) {
        let pin = |name: &str| config.pins.get(name).copied();
        self.cs = pin(CS);
        self.sck = pin(SCK);
        self.mosi = pin(MOSI);
        self.dc = pin(DC);
        self.bl = pin(BL);
    }

    fn claims(&self) -> Vec<Claim> {
        let spi = SpiClaim {
            cs_pin: self.cs,
            clk_pin: self.sck,
            mosi_pin: self.mosi,
            ..Default::default()
        };
        let mut claims = vec![Claim {
            what: Some(claim::What::Spi(spi)),
        }];
        claims.extend(self.dc.and_then(watches_pin));
        claims.extend(self.bl.and_then(reads_pwm_pin));
        claims
    }

    /// One transfer on the panel's chip select. With D/C low its bytes are
    /// commands; with D/C high they are the current command's parameters or
    /// pixels. A read is answered with zeros: the driver reads nothing it acts on.
    fn on_bus(&mut self, request: &BusRequest) -> Option<BusReply> {
        let Some(bus_request::Op::Spi(spi)) = &request.op else {
            return None;
        };
        let data = spi.pin_levels >> self.dc.unwrap_or(0) & 1 == 1;
        if data {
            self.data(&spi.tx);
        } else {
            for &c in &spi.tx {
                self.command(c);
            }
        }
        (spi.rx_len > 0).then(|| BusReply {
            correlation_id: request.correlation_id,
            ack: true,
            data: vec![0; spi.rx_len as usize],
            op: BusOp::Spi as i32,
        })
    }

    fn on_pwm(&mut self, pwm: &PwmState) {
        self.pwm = (pwm.period_ns > 0).then_some((pwm.period_ns, pwm.high_ns));
    }

    fn state(&self) -> Option<State> {
        let backlight = match self.pwm {
            Some((period, high)) => (high * 100 / period).to_string(),
            None => "none".into(),
        };
        Some(
            State::new()
                .set("on", self.lit())
                .set("backlight", backlight)
                .set("inverted", self.inverted)
                .set("width", WIDTH)
                .set("height", HEIGHT)
                .set("format", "rgba-rows"),
        )
    }

    /// The whole screen after a change: RGBA, rows top to bottom. A panel that
    /// is off or asleep is dark, whatever its memory holds.
    fn render(&mut self) -> Option<&[u8]> {
        if !std::mem::take(&mut self.dirty) {
            return None;
        }
        self.out.clear();
        self.out.reserve(HEADER + WIDTH * HEIGHT * 4);
        for v in [0, HEIGHT, WIDTH, HEIGHT] {
            self.out.extend_from_slice(&(v as u16).to_le_bytes());
        }
        if self.lit() {
            self.show();
        } else {
            self.out
                .extend((0..WIDTH * HEIGHT).flat_map(|_| [0, 0, 0, 0xFF]));
        }
        Some(&self.out)
    }
}

impl St7796 {
    fn lit(&self) -> bool {
        self.on && !self.asleep
    }

    /// Appends the memory as the glass shows it. Colour order and inversion act
    /// on the way out, so changing them recolours what is already there.
    fn show(&mut self) {
        let swapped = self.madctl & BGR == 0;
        let flip = if self.inverted { 0 } else { 0xFF };
        for p in self.fb.chunks_exact(4) {
            let (r, b) = if swapped { (p[2], p[0]) } else { (p[0], p[2]) };
            self.out
                .extend_from_slice(&[r ^ flip, p[1] ^ flip, b ^ flip, 0xFF]);
        }
    }

    /// A command: the one before it takes its parameters.
    fn command(&mut self, c: u8) {
        self.finish();
        self.cmd = Some(c);
        self.dirty = true;
        match c {
            SWRESET => {
                let pins = (self.cs, self.sck, self.mosi, self.dc, self.bl);
                *self = Self::default();
                (self.cs, self.sck, self.mosi, self.dc, self.bl) = pins;
            }
            SLPIN => self.asleep = true,
            SLPOUT => self.asleep = false,
            INVOFF => self.inverted = false,
            INVON => self.inverted = true,
            DISPOFF => self.on = false,
            DISPON => self.on = true,
            RAMWR | RAMWRC => {
                (self.x, self.y) = (self.cols.0, self.rows.0);
                self.part.clear();
            }
            _ => {}
        }
    }

    /// Parameters or pixels of the command under way.
    fn data(&mut self, tx: &[u8]) {
        match self.cmd {
            Some(RAMWR | RAMWRC) => self.pixels(tx),
            Some(_) => self
                .args
                .extend(tx.iter().take(4usize.saturating_sub(self.args.len()))),
            None => {}
        }
    }

    /// The command under way is over: apply its parameters.
    fn finish(&mut self) {
        let a = std::mem::take(&mut self.args);
        let span = |a: &[u8]| {
            (
                usize::from(a[0]) << 8 | usize::from(a[1]),
                usize::from(a[2]) << 8 | usize::from(a[3]),
            )
        };
        match (self.cmd, a.len()) {
            (Some(CASET), 4) => self.cols = span(&a),
            (Some(RASET), 4) => self.rows = span(&a),
            (Some(MADCTL), 1..) => {
                self.madctl = a[0];
                self.dirty = true;
            }
            (Some(COLMOD), 1..) => self.bpp = if a[0] & 7 == 5 { 2 } else { 3 },
            _ => {}
        }
    }

    fn pixels(&mut self, tx: &[u8]) {
        let bpp = self.bpp;
        let mut tx = tx;
        if !self.part.is_empty() {
            let take = (bpp - self.part.len()).min(tx.len());
            self.part.extend_from_slice(&tx[..take]);
            tx = &tx[take..];
            if self.part.len() < bpp {
                return;
            }
            let p = std::mem::take(&mut self.part);
            self.pixel(&p);
        }
        let whole = tx.len() / bpp * bpp;
        for p in tx[..whole].chunks_exact(bpp) {
            self.pixel(p);
        }
        self.part.extend_from_slice(&tx[whole..]);
    }

    /// One pixel at the cursor, which wraps to the window's first row when full.
    fn pixel(&mut self, p: &[u8]) {
        let [r, g, b] = match *p {
            [hi, lo] => {
                let v = u16::from(hi) << 8 | u16::from(lo);
                let (r, g, b) = ((v >> 11) as u8, (v >> 5 & 0x3F) as u8, (v & 0x1F) as u8);
                [r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2]
            }
            [r, g, b] => [r & 0xFC, g & 0xFC, b & 0xFC],
            _ => return,
        };
        let (x, y) = (self.x, self.y);
        if x < WIDTH && y < HEIGHT {
            let at = (y * WIDTH + x) * 4;
            self.fb[at..at + 4].copy_from_slice(&[r, g, b, 0xFF]);
            self.dirty = true;
        }
        self.x += 1;
        if self.x > self.cols.1 {
            self.x = self.cols.0;
            self.y = if self.y >= self.rows.1 {
                self.rows.0
            } else {
                self.y + 1
            };
        }
    }
}

// A whole screen with its header, which is more than any one transfer of pixels.
esp_part::export_part!(St7796, buffer = 1048576);

#[cfg(test)]
mod tests {
    use super::*;

    fn panel() -> St7796 {
        let mut p = St7796::default();
        let pins = [(CS, 10), (SCK, 12), (MOSI, 11), (DC, 46), (BL, 45)];
        p.configure(&PartConfig {
            pins: pins.iter().map(|(n, p)| (n.to_string(), *p)).collect(),
            ..Default::default()
        });
        p
    }

    /// A transfer with D/C at `dc_pin` set to `data` (true: data).
    fn transfer(p: &mut St7796, tx: &[u8], data: bool) {
        let pin_levels = if data { 1u64 << 46 } else { 0 };
        let spi = SpiTransfer {
            tx: tx.to_vec(),
            pin_levels,
            ..Default::default()
        };
        let request = BusRequest {
            op: Some(bus_request::Op::Spi(spi)),
            ..Default::default()
        };
        assert!(p.on_bus(&request).is_none(), "a write needs no answer");
    }

    fn command(p: &mut St7796, c: u8, args: &[u8]) {
        transfer(p, &[c], false);
        transfer(p, args, true);
    }

    fn lit_panel() -> St7796 {
        let mut p = panel();
        for c in [SLPOUT, DISPON, INVON] {
            command(&mut p, c, &[]);
        }
        command(&mut p, MADCTL, &[BGR]);
        p
    }

    fn screen(p: &mut St7796) -> Vec<u8> {
        p.render().expect("something changed").to_vec()
    }

    #[test]
    fn a_dark_panel_lights_with_its_memory_after_sleep_out_and_display_on() {
        let mut p = panel();
        command(&mut p, INVON, &[]);
        command(&mut p, MADCTL, &[BGR]);
        command(&mut p, CASET, &[0, 0, 0, 0]);
        command(&mut p, RASET, &[0, 0, 0, 0]);
        command(&mut p, RAMWR, &[0xF8, 0x00]);
        assert_eq!(
            screen(&mut p)[HEADER..HEADER + 4],
            [0, 0, 0, 0xFF],
            "asleep: dark"
        );
        command(&mut p, SLPOUT, &[]);
        command(&mut p, DISPON, &[]);
        assert_eq!(
            screen(&mut p)[HEADER..HEADER + 4],
            [255, 0, 0, 0xFF],
            "the memory shows"
        );
    }

    #[test]
    fn rgb565_is_big_endian_on_the_wire_and_lands_at_the_cursor() {
        let mut p = lit_panel();
        command(&mut p, CASET, &[0, 10, 0, 11]);
        command(&mut p, RASET, &[0, 20, 0, 20]);
        command(&mut p, RAMWR, &[0xF8, 0x00, 0x07, 0xE0]);
        let out = screen(&mut p);
        let at = |x: usize, y: usize| HEADER + (y * WIDTH + x) * 4;
        assert_eq!(out[at(10, 20)..at(10, 20) + 4], [255, 0, 0, 255]);
        assert_eq!(out[at(11, 20)..at(11, 20) + 4], [0, 255, 0, 255]);
    }

    #[test]
    fn a_backlight_pwm_is_a_percentage_in_state() {
        let mut p = panel();
        p.on_pwm(&PwmState {
            pin: 45,
            period_ns: 200_000,
            high_ns: 50_000,
        });
        assert_eq!(p.state().unwrap().get("backlight"), Some("25"));
    }

    /// What one pixel of pure red looks like with these MADCTL bits and inversion command.
    fn red_shows_as(madctl: u8, inversion: u8) -> [u8; 4] {
        let mut p = panel();
        command(&mut p, SLPOUT, &[]);
        command(&mut p, DISPON, &[]);
        command(&mut p, inversion, &[]);
        command(&mut p, MADCTL, &[madctl]);
        command(&mut p, RAMWR, &[0xF8, 0x00]);
        screen(&mut p)[HEADER..HEADER + 4].try_into().unwrap()
    }

    // As the manufacturer sets this panel up: BGR bit set, inversion on.
    #[test]
    fn with_bgr_and_inversion_on_the_colours_show_as_sent() {
        assert_eq!(red_shows_as(BGR, INVON), [255, 0, 0, 255]);
    }

    #[test]
    fn without_the_bgr_bit_red_and_blue_are_swapped() {
        assert_eq!(red_shows_as(0, INVON), [0, 0, 255, 255]);
    }

    #[test]
    fn with_inversion_off_the_picture_is_inverted() {
        assert_eq!(red_shows_as(BGR, INVOFF), [0, 255, 255, 255]);
    }
}
