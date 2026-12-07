#ifndef PIXAQ_LGFX_SETUP_H
#define PIXAQ_LGFX_SETUP_H
// ---------------------------------------------------------------------------
// LovyanGFX configuration for the 240x240 ST7789 panel on an ESP32-C3 SuperMini.
//
// Defaults use Seeed XIAO ESP32-C3 pin names (Dx = the silkscreen label):
//   SCLK D4 (GPIO6) / MOSI D5 (GPIO7) / DC D2 (GPIO4) / CS D3 (GPIO5)
//   RST tie to 3V3 (or wire it and set PIN_TFT_RST)
//   no BLK pin on this LCD: PIN_TFT_BLK stays -1 and the backlight is always on
//
// Any pin works for SPI on the C3 through the GPIO matrix, so rerouting is
// just -D defines, e.g.:
//   -DPIN_TFT_SCLK=8 -DPIN_TFT_MOSI=10 -DPIN_TFT_DC=4 -DPIN_TFT_CS=5
// Avoid GPIO9 (boot button) and GPIO18/19 (the USB port) unless you know
// what you are doing.
// ---------------------------------------------------------------------------
#define LGFX_USE_V1
#include <LovyanGFX.hpp>

#ifndef PIN_TFT_SCLK
#define PIN_TFT_SCLK 6
#endif
#ifndef PIN_TFT_MOSI
#define PIN_TFT_MOSI 7
#endif
#ifndef PIN_TFT_DC
#define PIN_TFT_DC    4
#endif
#ifndef PIN_TFT_CS
#define PIN_TFT_CS    5
#endif
#define PIN_TFT_RST  -1     // set to the GPIO it is wired to, if it is wired
#define PIN_TFT_BLK  -1     // this LCD has no BLK pin: the backlight is always on

// Back to the panel's rated 80MHz. The 40MHz detour was a guess (corrupted SPI
// frames putting the panel to sleep) that the hardware never confirmed - the
// blackouts also happened on 40MHz, and stopped after a replug, which points at
// reset/power rather than the bus. Kept as a one-line fallback if tearing shows
// up on longer dupont runs.
#define TFT_SPI_FREQ 80000000

class LGFX : public lgfx::LGFX_Device {
    lgfx::Panel_ST7789 _panel;
    lgfx::Bus_SPI      _bus;

public:
    LGFX()
    {
        {
            auto cfg = _bus.config();
            cfg.spi_host    = SPI2_HOST;
            cfg.spi_mode    = 0;
            cfg.freq_write  = TFT_SPI_FREQ;
            cfg.freq_read   = 16000000;
            cfg.spi_3wire   = false;
            cfg.use_lock    = true;
            cfg.dma_channel = SPI_DMA_CH_AUTO;
            cfg.pin_sclk = PIN_TFT_SCLK;
            cfg.pin_mosi = PIN_TFT_MOSI;
            cfg.pin_miso = -1;
            cfg.pin_dc   = PIN_TFT_DC;
            _bus.config(cfg);
            _panel.setBus(&_bus);
        }
        {
            auto cfg = _panel.config();
            cfg.pin_cs   = PIN_TFT_CS;
            cfg.pin_rst  = PIN_TFT_RST;
            cfg.pin_busy = -1;
            cfg.panel_width     = 240;   // 1.54" square panel; setRotation(0) -> 240x240
            cfg.panel_height    = 240;
            cfg.offset_x        = 0;
            cfg.offset_y        = 0;
            cfg.offset_rotation = 0;
            cfg.readable        = false;
            cfg.invert          = true;
            cfg.rgb_order       = false; // BGR
            cfg.dlen_16bit      = false;
            cfg.bus_shared      = false;
            _panel.config(cfg);
        }
        setPanel(&_panel);
    }
};

#endif // PIXAQ_LGFX_SETUP_H
