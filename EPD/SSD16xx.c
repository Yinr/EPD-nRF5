/**
 * Based on GDEH042Z96 driver from Good Display
 * https://www.good-display.com/product/214.html
 */
#include "EPD_driver.h"
#include "nrf_log.h"

// Driver command list.
#define CMD_GDO_CTR 0x01            // Driver Output control
#define CMD_GDV_CTRL 0x03           // Gate Driving voltage Control
#define CMD_SDV_CTRL 0x04           // Source Driving voltage Control
#define CMD_SOFTSTART 0x0C          // Booster Soft start Control
#define CMD_GSCAN_START 0x0F        // Gate scan start position
#define CMD_SLEEP_MODE 0x10         // Deep Sleep mode
#define CMD_ENTRY_MODE 0x11         // Data Entry mode setting
#define CMD_SW_RESET 0x12           // SW RESET
#define CMD_HV_RD_DETECT 0x14       // HV Ready Detection
#define CMD_VCI_DETECT 0x15         // VCI Detection
#define CMD_TSENSOR_CTRL 0x18       // Temperature Sensor Control
#define CMD_TSENSOR_WRITE 0x1A      // Temperature Sensor Control (Write to temperature register)
#define CMD_TSENSOR_READ 0x1B       // Temperature Sensor Control (Read from temperature register)
#define CMD_TSENSOR_WRITE_EXT 0x1C  // Temperature Sensor Control (Write Command to External temperature sensor)
#define CMD_MASTER_ACTIVATE 0x20    // Master Activation
#define CMD_DISP_CTRL1 0x21         // Display Update Control 1
#define CMD_DISP_CTRL2 0x22         // Display Update Control 2
#define CMD_WRITE_RAM1 0x24         // Write RAM (BW)
#define CMD_WRITE_RAM2 0x26         // Write RAM (RED)
#define CMD_READ_RAM 0x27           // Read RAM
#define CMD_VCOM_SENSE 0x28         // VCOM Sense
#define CMD_VCOM_SENSE_DURATON 0x29 // VCOM Sense Duration
#define CMD_PRGM_VCOM_OTP 0x2A      // Program VCOM OTP
#define CMD_VCOM_CTRL 0x2B          // Write Register for VCOM Control
#define CMD_VCOM_VOLTAGE 0x2C       // Write VCOM register
#define CMD_READ_OTP_REG 0x2D       // OTP Register Read for Display Option
#define CMD_READ_USER_ID 0x2E       // User ID Read
#define CMD_READ_STATUS 0x2F        // Status Bit Read
#define CMD_PRGM_WS_OTP 0x30        // Program WS OTP
#define CMD_LOAD_WS_OTP 0x31        // Load WS OTP
#define CMD_WRITE_LUT 0x32          // Write LUT register
#define CMD_READ_LUT 0x33           // Read LUT
#define CMD_CRC_CALC 0x34           // CRC calculation
#define CMD_CRC_STATUS 0x35         // CRC Status Read
#define CMD_PRGM_OTP_SELECTION 0x36 // Program OTP selection
#define CMD_OTP_SELECTION_CTRL 0x37 // Write OTP selection
#define CMD_USER_ID_CTRL 0x38       // Write Register for User ID
#define CMD_OTP_PROG_MODE 0x39      // OTP program mode
#define CMD_DUMMY_LINE 0x3A         // Set dummy line period
#define CMD_GATE_LINE_WIDTH 0x3B    // Set Gate line width
#define CMD_BORDER_CTRL 0x3C        // Border Waveform Control
#define CMD_RAM_READ_CTRL 0x41      // Read RAM Option
#define CMD_RAM_XPOS 0x44           // Set RAM X - address Start / End position
#define CMD_RAM_YPOS 0x45           // Set Ram Y- address Start / End position
#define CMD_AUTO_WRITE_RED_RAM 0x46 // Auto Write RED RAM for Regular Pattern
#define CMD_AUTO_WRITE_BW_RAM 0x47  // Auto Write B/W RAM for Regular Pattern
#define CMD_RAM_XCOUNT 0x4E         // Set RAM X address counter
#define CMD_RAM_YCOUNT 0x4F         // Set RAM Y address counter
#define CMD_ANALOG_BLOCK_CTRL 0x74  // Set Analog Block Control
#define CMD_DIGITAL_BLOCK_CTRL 0x7E // Set Digital Block Control
#define CMD_NOP 0x7F                // NOP

// Runtime state for SSD16xx refresh mode and optional custom LUT
static epd_update_mode_t s_update_mode = EPD_UPDATE_FULL;
static const uint8_t *s_custom_lut = NULL;
static uint16_t s_custom_lut_len = 0;

// v18 内置波形表（2026-12-03 W24 从 v18 运行中的 .data 实机 dump：
//   mode==0 -> ptrB 0x200023F8 -> k_lut_full   （全刷，配合 0x22=0xF7）
//   mode!=0 -> ptrA 0x20002388 -> k_lut_partial（局刷，配合 0x22=0xC7）
// v18 的全局结构是 {u8 mode; pad3; ptrA; ptrB; u16 len}，len 恒为 100，
// 所以每次刷新都发「0x32 + 100 字节」，再由表尾给出
//   0x2C<-p[104]=0x50、0x3A<-p[105]=0x0F、0x3B<-p[106]=0x0C。
// 数组按 112 字节保存，使 WriteLUT 里 p[len+4..len+6] 的越界读取落在本表尾部，
// 复刻 v18 的取值（不是垃圾，是波形时序参数）。
#define SSD16XX_V18_LUT_LEN 100

static const uint8_t k_lut_full[112] = {
    0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x0F, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x01,
    0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x01,
    0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x01,
    0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x01,
    0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x01,
    0x15, 0x41, 0xA8, 0x32, 0x50, 0x0F, 0x0C, 0x00, 0x00, 0x00,
    0x00, 0x00,
};

static const uint8_t k_lut_partial[112] = {
    0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x15, 0x05, 0x03, 0x00, 0x01, 0x06, 0x06, 0x00, 0x00, 0x00,
    0x03, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x15, 0x41, 0xA8, 0x32, 0x50, 0x0F, 0x0C, 0x00, 0x00, 0x00,
    0x00, 0x00,
};

// v18 固件（nrf52811_ali29_noCE_v18局刷test0903.hex）SSD16xx_WriteLUT @0x1A8A4
// 的逐指令复刻。与旧实现的三点差异，都是 bin 的真实行为：
//   1. 没有 NULL / len==0 门控 —— bin 里 0x32 一定会发出，后随 len 个字节。
//   2. 之后无条件写 0x03(1B) 与 0x04(3B)，取 lut[len..len+3]（命令 @0x1A8C2、@0x1A8D0）。
//   3. 再按 len 分叉（@0x1A8F4 cmp len,#0x46）：
//        len == 70 -> 0x3A<-lut[74]、0x3B<-lut[75]（@0x1A92E）
//        其他      -> 0x2C<-lut[len+4]、0x3A<-lut[len+5]、0x3B<-lut[len+6]（@0x1A8FA）
// 于是 len==0/ptr==NULL 时 bin 读的是地址 0x0..0x6（异常向量表 00 04 00 20 81 0A 00），
// 实际下发 0x03=0x00 / 0x04=04 00 20 / 0x2C=0x81 / 0x3A=0x0A / 0x3B=0x00。
// 这是实机验证过的行为，不要按 SSD1619A 手册去"修正"成 len>0 才写。
static void SSD16xx_WriteLUT(const uint8_t *lut, uint16_t len)
{
    // 显式走 0x00000000 基址，避免编译器把 lut==NULL 的取址当未定义行为优化掉。
    const volatile uint8_t *p = (lut != NULL) ? lut : (const volatile uint8_t *)0x00000000u;

    EPD_WriteCmd(CMD_WRITE_LUT);
    // Casting away const is safe as EPD_WriteData does not modify the buffer
    EPD_WriteData((uint8_t *)lut, (uint8_t)len);

    EPD_Write(CMD_GDV_CTRL, p[len]);
    EPD_Write(CMD_SDV_CTRL, p[len + 1], p[len + 2], p[len + 3]);

    if (len == 70) {
        // 手册 6.7 的 76 字节 WS 布局：byte74 -> 0x3A，byte75 -> 0x3B，VCOM 走 OTP
        EPD_Write(CMD_DUMMY_LINE, p[len + 4]);
        EPD_Write(CMD_GATE_LINE_WIDTH, p[len + 5]);
    } else {
        EPD_Write(CMD_VCOM_VOLTAGE, p[len + 4]);
        EPD_Write(CMD_DUMMY_LINE, p[len + 5]);
        EPD_Write(CMD_GATE_LINE_WIDTH, p[len + 6]);
    }
}

static void SSD16xx_WaitBusy(uint16_t timeout)
{
    EPD_WaitBusy(HIGH, timeout);
}

static void SSD16xx_Update(uint8_t seq)
{
    EPD_Write(CMD_DISP_CTRL2, seq);
    EPD_WriteCmd(CMD_MASTER_ACTIVATE);
}

// 脏区跟踪。注意：v18 bin 的 Refresh 不用脏区（恒整窗），所以这套账现在只是
// 内部记录，不再决定刷新窗口，也不产生任何 SPI 字节。保留是为了不动 Clear/Write_Image
// 的既有结构；如要「连根删」，需同时删掉下面两个函数和 3 个调用点。
static bool s_dirty_valid = false;
static uint16_t s_dirty_x = 0, s_dirty_y = 0, s_dirty_w = 0, s_dirty_h = 0;

static void SSD16xx_Dirty_Reset(void)
{
    s_dirty_valid = false;
    s_dirty_x = s_dirty_y = s_dirty_w = s_dirty_h = 0;
}

static void SSD16xx_Dirty_Update(uint16_t x, uint16_t y, uint16_t w, uint16_t h)
{
    if (w == 0 || h == 0) return;
    if (!s_dirty_valid) {
        s_dirty_valid = true;
        s_dirty_x = x; s_dirty_y = y; s_dirty_w = w; s_dirty_h = h;
        return;
    }
    uint16_t x2 = (s_dirty_x + s_dirty_w);
    uint16_t y2 = (s_dirty_y + s_dirty_h);
    uint16_t nx2 = (x + w);
    uint16_t ny2 = (y + h);
    uint16_t nx = (x < s_dirty_x) ? x : s_dirty_x;
    uint16_t ny = (y < s_dirty_y) ? y : s_dirty_y;
    uint16_t mx2 = (nx2 > x2) ? nx2 : x2;
    uint16_t my2 = (ny2 > y2) ? ny2 : y2;
    s_dirty_x = nx;
    s_dirty_y = ny;
    s_dirty_w = (mx2 > nx) ? (mx2 - nx) : 0;
    s_dirty_h = (my2 > ny) ? (my2 - ny) : 0;
}

int8_t SSD16xx_Read_Temp(epd_model_t *epd)
{
    SSD16xx_Update(0xB1);
    SSD16xx_WaitBusy(500);
    EPD_WriteCmd(CMD_TSENSOR_READ);
    return (int8_t)EPD_ReadByte();
}

static void _setPartialRamArea(epd_model_t *epd, uint16_t x, uint16_t y, uint16_t w, uint16_t h)
{
    EPD_Write(CMD_ENTRY_MODE, 0x03); // set ram entry mode: x increase, y increase
    if (epd->drv->ic == EPD_DRIVER_IC_SSD1677) {
        EPD_Write(CMD_RAM_XPOS,
                  x % 256, x / 256,
                  (x + w - 1) % 256,
                  (x + w - 1) / 256);
        EPD_Write(CMD_RAM_XCOUNT, x % 256, x / 256);
        // SSD1677 没有可比对的 bin，沿用原发送顺序（0x45 落在 0x4E 之后）
        EPD_Write(CMD_RAM_YPOS,
                  y % 256, y / 256,
                  (y + h - 1) % 256,
                  (y + h - 1) / 256);
    } else {
        // v18 bin _setPartialRamArea @0x1CEA8 的寄存器顺序与字节数：
        //   0x11(1B, 0x03) -> 0x44(2B: x>>3, (x+w-1)>>3)
        //   -> 0x45(4B: y低, y高, (y+h-1)低, (y+h-1)高) -> 0x4E(1B: x>>3) -> 0x4F(2B: y低, y高)
        // 要点：0x45 只发一次。旧实现在 if/else 之外又补发了一次 0x45，
        // 两次值相同（幂等，无可见影响），但不是与 bin 字节等价，故删除。
        EPD_Write(CMD_RAM_XPOS, x / 8, (x + w - 1) / 8);
        EPD_Write(CMD_RAM_YPOS,
                  y % 256, y / 256,
                  (y + h - 1) % 256,
                  (y + h - 1) / 256);
        EPD_Write(CMD_RAM_XCOUNT, x / 8);
    }
    EPD_Write(CMD_RAM_YCOUNT, y % 256, y / 256);
}

void SSD16xx_Dump_LUT(void)
{
    uint8_t lut[128];

    EPD_WriteCmd(CMD_READ_LUT);
    EPD_ReadData(lut, sizeof(lut));

    NRF_LOG_DEBUG("=== LUT BEGIN ===\n");
    NRF_LOG_HEXDUMP_DEBUG(lut, sizeof(lut));
    NRF_LOG_DEBUG("=== LUT END ===\n");
}

void SSD16xx_Init(epd_model_t *epd)
{
    EPD_Reset(HIGH, 10);

    EPD_WriteCmd(CMD_SW_RESET);
    SSD16xx_WaitBusy(200);

    EPD_Write(CMD_BORDER_CTRL, 0x01);
    EPD_Write(CMD_TSENSOR_CTRL, 0x80);

    // Reset runtime state
    s_update_mode = EPD_UPDATE_FULL;
    s_custom_lut = NULL;
    s_custom_lut_len = 0;
    SSD16xx_Dirty_Reset();

    _setPartialRamArea(epd, 0, 0, epd->width, epd->height);
}

static void SSD16xx_Refresh(epd_model_t *epd)
{
    EPD_Write(CMD_DISP_CTRL1, epd->color == BWR ? 0x80 : 0x40, 0x00);

    // v18 bin @0x1BEC2：WriteLUT 每次刷新都无条件调用（bin 无 ptr/len 门控）。
    // bin 按 mode 字节在 ptrA(+4)/ptrB(+8) 之间选：mode==0 -> ptrB(全刷表)、mode!=0 -> ptrA(局刷表)。
    // W24 起默认装载 v18 的两张 100 字节波形表；只有显式 set_custom_lut 时才覆盖。
    if (s_custom_lut != NULL) {
        SSD16xx_WriteLUT(s_custom_lut, s_custom_lut_len);
    } else {
        SSD16xx_WriteLUT((s_update_mode == EPD_UPDATE_PARTIAL) ? k_lut_partial : k_lut_full,
                         SSD16XX_V18_LUT_LEN);
    }

    NRF_LOG_DEBUG("[EPD]: refresh begin\n");
    // v18 bin 的 Refresh 里**没有**温度读取。旧实现把 SSD16xx_Read_Temp 塞在 NRF_LOG_DEBUG
    // 的参数里，一旦开日志就会多发 0x22=0xB1 + 0x20 + WaitBusy(500) + 0x1b 一串 SPI，
    // 偏离 bin。为保证「开日志也不偏离」，这里不读温；温度走 BLE 服务里的 read_temp。

    uint8_t seq = (s_update_mode == EPD_UPDATE_PARTIAL) ? 0xC7 : 0xF7;
    SSD16xx_Update(seq);      // bin @0x1BED0：0x22 <- 0xC7(局)/0xF7(全)，随后 0x20
    SSD16xx_WaitBusy(15000);  // bin @0x1BED4 movw r0,#0x3A98 —— 全刷/局刷统一 15s
    NRF_LOG_DEBUG("[EPD]: refresh end\n");


    // v18 bin @0x1BEDC–@0x1BEE4：刷新窗口是在 delay(15000) **之后**才设的，
    // 且恒为整窗 (0,0,W,H)，bin 的 Refresh 里没有 dirty 分支（贴图用的窗口由
    // SSD16xx_Write_Image 自己设）。随后 @0x1BEEC tail-call Update(0x83) 掉电。
    _setPartialRamArea(epd, 0, 0, epd->width, epd->height); // DO NOT REMOVE!
    SSD16xx_Update(0x83);                              // power off

    // Clear dirty region after successful refresh
    SSD16xx_Dirty_Reset();
}

void SSD16xx_Clear(epd_model_t *epd, bool refresh)
{
    uint32_t ram_bytes = ((epd->width + 7) / 8) * epd->height;

    _setPartialRamArea(epd, 0, 0, epd->width, epd->height);

    EPD_FillRAM(CMD_WRITE_RAM1, 0xFF, ram_bytes);
    EPD_FillRAM(CMD_WRITE_RAM2, 0xFF, ram_bytes);

    // Mark whole screen dirty
    SSD16xx_Dirty_Update(0, 0, epd->width, epd->height);

    if (refresh)
        SSD16xx_Refresh(epd);
}

void SSD16xx_Write_Image(epd_model_t *epd, uint8_t *black, uint8_t *color, uint16_t x, uint16_t y, uint16_t w, uint16_t h)
{
    uint16_t wb = (w + 7) / 8; // width bytes, bitmaps are padded
    x -= x % 8;                // byte boundary
    w = wb * 8;                // byte boundary
    if (x + w > epd->width || y + h > epd->height)
        return;

    _setPartialRamArea(epd, x, y, w, h);

    EPD_WriteCmd(CMD_WRITE_RAM1);
    for (uint16_t i = 0; i < h; i++)
    {
        for (uint16_t j = 0; j < w / 8; j++)
            EPD_WriteByte(black ? black[j + i * wb] : 0xFF);
    }
    EPD_WriteCmd(CMD_WRITE_RAM2);
    for (uint16_t i = 0; i < h; i++)
    {
        for (uint16_t j = 0; j < w / 8; j++)
        {
            if (epd->color == BWR)
                EPD_WriteByte(color ? color[j + i * wb] : 0xFF);
            else
                EPD_WriteByte(black[j + i * wb]);
        }
    }

    // Update dirty region for partial refresh
    SSD16xx_Dirty_Update(x, y, w, h);
}

void SSD16xx_Write_Ram(epd_model_t *epd, uint8_t cfg, uint8_t *data, uint8_t len)
{
    bool begin = (cfg >> 4) == 0x00;
    bool black = (cfg & 0x0F) == 0x0F;
    if (begin) {
        if (epd->color == BWR)
            EPD_WriteCmd(black ? CMD_WRITE_RAM1 : CMD_WRITE_RAM2);
        else
            EPD_WriteCmd(CMD_WRITE_RAM1);
    }
    EPD_WriteData(data, len);
}

void SSD16xx_Sleep(epd_model_t *epd)
{
    EPD_Write(CMD_SLEEP_MODE, 0x01);
    delay(100);
}

static void SSD16xx_Set_Update_Mode(epd_model_t *epd, epd_update_mode_t mode)
{
    (void)epd;
    s_update_mode = mode;
}

static void SSD16xx_Set_Custom_LUT(epd_model_t *epd, const uint8_t *lut, uint16_t len)
{
    (void)epd;
    s_custom_lut = lut;
    s_custom_lut_len = len;
}

static epd_driver_t epd_drv_ssd1619 = {
    .ic = EPD_DRIVER_IC_SSD1619,
    .init = SSD16xx_Init,
    .clear = SSD16xx_Clear,
    .write_image = SSD16xx_Write_Image,
    .write_ram = SSD16xx_Write_Ram,
    .refresh = SSD16xx_Refresh,
    .sleep = SSD16xx_Sleep,
    .read_temp = SSD16xx_Read_Temp,
    .set_update_mode = SSD16xx_Set_Update_Mode,
    .set_custom_lut = SSD16xx_Set_Custom_LUT,
};

static epd_driver_t epd_drv_ssd1677 = {
    .ic = EPD_DRIVER_IC_SSD1677,
    .init = SSD16xx_Init,
    .clear = SSD16xx_Clear,
    .write_image = SSD16xx_Write_Image,
    .write_ram = SSD16xx_Write_Ram,
    .refresh = SSD16xx_Refresh,
    .sleep = SSD16xx_Sleep,
    .read_temp = SSD16xx_Read_Temp,
    .set_update_mode = SSD16xx_Set_Update_Mode,
    .set_custom_lut = SSD16xx_Set_Custom_LUT,
};

// SSD1619 2.9" 128x296 (portrait) Black/White/Red
const epd_model_t epd_ssd1619_420_bwr = {
    .id = EPD_SSD1619_420_BWR,
    .color = BWR,
    .drv = &epd_drv_ssd1619,
    .width = 128,
    .height = 296,
};

// SSD1619 2.9" 128x296 (portrait) Black/White
const epd_model_t epd_ssd1619_420_bw = {
    .id = EPD_SSD1619_420_BW,
    .color = BW,
    .drv = &epd_drv_ssd1619,
    .width = 128,
    .height = 296,
};

// SSD1677 880x528 Black/White/Red
const epd_model_t epd_ssd1677_750_bwr = {
    .id = EPD_SSD1677_750_HD_BWR,
    .color = BWR,
    .drv = &epd_drv_ssd1677,
    .width = 880,
    .height = 528,
};

// SSD1677 880x528 Black/White
const epd_model_t epd_ssd1677_750_bw = {
    .id = EPD_SSD1677_750_HD_BW,
    .color = BW,
    .drv = &epd_drv_ssd1677,
    .width = 880,
    .height = 528,
};
