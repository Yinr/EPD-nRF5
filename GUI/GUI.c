#include "fonts.h"
#include "Lunar.h"
#include "GUI.h"
#include <time.h>
#include <stdio.h>

#define ARRAY_SIZE(arr) (sizeof(arr) / sizeof((arr)[0]))
#define GFX_printf_styled(gfx, fg, bg, font, ...) \
            GFX_setTextColor(gfx, fg, bg);        \
            GFX_setFont(gfx, font);               \
            GFX_printf(gfx, __VA_ARGS__);

bool short_calendar = false;


typedef struct {
    uint8_t month;
    uint8_t day;
    char name[10]; // 3x3+1
} Festival;

static const Festival festivals[] = {
    { 1,  1, "元旦节"},
    { 2, 14, "情人节"},
    { 3,  8, "妇女节"},
    { 3, 12, "植树节"},
    { 4,  1, "愚人节"},
    { 5,  1, "劳动节"},
    { 5,  4, "青年节"},
    { 6,  1, "儿童节"},
    { 7,  1, "建党节"},
    { 8,  1, "建军节"},
    { 9, 10, "教师节"},
    {10,  1, "国庆节"},
    {11,  1, "万圣节"},
    {12, 24, "平安夜"},
    {12, 25, "圣诞节"},
};

static const Festival festivals_lunar[] = {
    { 1,  1, "春节"  },
    { 1, 15, "元宵节"},
    { 2,  2, "龙抬头"},
    { 5,  5, "端午节"},
    { 7,  7, "七夕节"},
    { 7, 15, "中元节"},
    { 8, 15, "中秋节"},
    { 9,  9, "重阳节"},
    {10,  1, "寒衣节"},
    {12,  8, "腊八节"},
    {12, 30, "除夕"  },
};

// 放假和调休数据，每年更新
#define HOLIDAY_YEAR 2025
static const uint16_t holidays[] = {
    0x0101, 0x111A, 0x011C, 0x011D, 0x011E, 0x011F, 0x0201, 0x0202,
    0x0202, 0x0203, 0x0204, 0x1208, 0x0404, 0x0405, 0x0406, 0x141B,
    0x0501, 0x0502, 0x0503, 0x0504, 0x0505, 0x051F, 0x0601, 0x0602,
    0x191C, 0x0A01, 0x0A02, 0x0A03, 0x0A04, 0x0A05, 0x0A06, 0x0A07,
    0x0A08, 0x1A0B,
};

static bool __attribute__((unused)) GetHoliday(uint8_t mon, uint8_t day, bool *work)
{
    for (uint8_t i = 0; i < ARRAY_SIZE(holidays); i++) {
        if (((holidays[i] >> 8) & 0xF) == mon && (holidays[i] & 0xFF) == day) {
            *work = ((holidays[i] >> 12) & 0xF) > 0;
            return true;
        }
    }
    return false;
}

static bool __attribute__((unused)) GetFestival(uint16_t year, uint8_t mon, uint8_t day, uint8_t week,
                        struct Lunar_Date *Lunar, char *festival)
{
    // 农历节日
    for (uint8_t i = 0; i < ARRAY_SIZE(festivals_lunar); i++) {
        if (Lunar->Month == festivals_lunar[i].month && Lunar->Date == festivals_lunar[i].day) {
            strcpy(festival, festivals_lunar[i].name);
            return true;
        }
    }

    // 除夕：春节前一天（12/29 或 12/30），12/30 已在上面判断
    if (Lunar->Month == 12 && Lunar->Date == 29) {
        struct Lunar_Date nextLunar;
        struct devtm tm = {year, mon, day, 0, 0, 0, week};
        transformTime(transformTimeStruct(&tm) + 86400, &tm);
        LUNAR_SolarToLunar(&nextLunar, tm.tm_year + YEAR0, tm.tm_mon + 1, tm.tm_mday);
        if (nextLunar.Month == 1 && nextLunar.Date == 1) {
            strcpy(festival, "除夕");
            return true;
        }
    }
    // 母亲节: 五月第二个星期日
    if (mon == 5 && week == 0 && day >= 8 && day <= 14) {
        strcpy(festival, "母亲节");
        return true;
    }
    // 父亲节: 六月第三个星期日
    if (mon == 6 && week == 0 && day >= 15 && day <= 21) {
        strcpy(festival, "父亲节");
        return true;
    }
    // 感恩节：十一月第四个星期四
    if (mon == 11 && week == 4 && day >= 22 && day <= 28) {
        strcpy(festival, "感恩节");
        return true;
    }

    // 公历节日
    for (uint8_t i = 0; i < ARRAY_SIZE(festivals); i++) {
        if (mon == festivals[i].month && day == festivals[i].day) {
            strcpy(festival, festivals[i].name);
            return true;
        }
    }

    // 二十四节气
    uint8_t JQdate;
    if (GetJieQi(year, mon, day, &JQdate) && JQdate == day) {
        uint8_t JQ = (mon - 1) * 2;
        if (day >= 15) JQ++;
        strcpy(festival, JieQiStr[JQ]);
        if (JQ == 6) // 清明
            strcat(festival, "节");

        return true;
    }

    return false;
}

static void DrawTimeSyncTip(Adafruit_GFX *gfx, gui_data_t *data)
{
    const char *title = "SYNC TIME!";
    const char *url = "https://epd-nrf5.lolicon.in";

    int16_t box_w = GFX_getUTF8Width(gfx, url) + 24;
    int16_t box_h = 55;
    int16_t box_x = (data->width - box_w) / 2;
    int16_t box_y = (data->height - box_h) / 2;

    if (box_x < 0) box_x = 0;
    if (box_y < 0) box_y = 0;
    if (box_x + box_w > data->width) box_w = data->width - box_x;

    GFX_setFont(gfx, u8g2_font_wqy9_t_lunar);
    GFX_fillRect(gfx, box_x, box_y, box_w, box_h, GFX_WHITE);
    GFX_drawRoundRect(gfx, box_x, box_y, box_w, box_h, 5, GFX_BLACK);

    GFX_setTextColor(gfx, GFX_RED, GFX_WHITE);
    GFX_setCursor(gfx, box_x + (box_w - GFX_getUTF8Width(gfx, title)) / 2, box_y + 18);
    GFX_printf(gfx, title);

    GFX_setTextColor(gfx, GFX_BLACK, GFX_WHITE);
    GFX_setCursor(gfx, box_x + (box_w - GFX_getUTF8Width(gfx, url)) / 2, box_y + 32);
    GFX_printf(gfx, url);

    GFX_setCursor(gfx, box_x + (box_w - GFX_getUTF8Width(gfx, data->ssid)) / 2, box_y + 46);
    GFX_printf(gfx, data->ssid);
}

/* Routine to Draw Large 7-Segment formated number
   Contributed by William Zaggle.

   int n - The number to be displayed
   int xLoc = The x location of the upper left corner of the number
   int yLoc = The y location of the upper left corner of the number
   int cS = The size of the number.
   fC is the foreground color of the number
   bC is the background color of the number (prevents having to clear previous space)
   nD is the number of digit spaces to occupy (must include space for minus sign for numbers < 0).

   width: nD*(11*cS+2)-2*cS
   height: 20*cS+4

   https://forum.arduino.cc/t/fast-7-segment-number-display-for-tft/296619/4
*/

static void Draw7Number(Adafruit_GFX *gfx, int n, unsigned int xLoc, unsigned int yLoc, char cS, unsigned int fC, unsigned int bC, int nD) {
    unsigned int num=abs(n),i,t,w,col,h,a,b,j=1,d=0,S2=5*cS,S3=2*cS,S4=7*cS,x1=cS+1,x2=S3+S2+1,y1=yLoc+x1,y3=yLoc+S3+S4+1;
    unsigned int seg[7][3]={{x1,yLoc,1},{x2,y1,0},{x2,y3+x1,0},{x1,(2*y3)-yLoc,1},{0,y3+x1,0},{0,y1,0},{x1,y3,1}};
    unsigned char nums[12]={0x3F,0x06,0x5B,0x4F,0x66,0x6D,0x7D,0x07,0x7F,0x6F,0x00,0x40},c=(c=abs(cS))>10?10:(c<1)?1:c,cnt=(cnt=abs(nD))>10?10:(cnt<1)?1:cnt;
    for (xLoc+=cnt*(d=S2+(3*S3)+2);cnt>0;cnt--){
      for (i=(num>9)?num%10:((!cnt)&&(n<0))?11:((nD<0)&&(!num))?10:num,xLoc-=d,num/=10,j=0;j<7;++j){
        col=(nums[i]&(1<<j))?fC:bC;
        if (seg[j][2])for(w=S2,t=seg[j][1]+S3,h=seg[j][1]+cS,a=xLoc+seg[j][0]+cS,b=seg[j][1];b<h;b++,a--,w+=2)GFX_drawFastHLine(gfx,a,b,w,col);
        else for(w=S4,t=xLoc+seg[j][0]+S3,h=xLoc+seg[j][0]+cS,b=xLoc+seg[j][0],a=seg[j][1]+cS;b<h;b++,a--,w+=2)GFX_drawFastVLine(gfx,b,a,w,col);
        for (;b<t;b++,a++,w-=2)seg[j][2]?GFX_drawFastHLine(gfx,a,b,w,col):GFX_drawFastVLine(gfx,b,a,w,col);
        }
    }
}

static void DrawBattery(Adafruit_GFX *gfx, int16_t x, int16_t y, float voltage)
{
    int32_t mv = (int32_t)((double)voltage * 1000.0 + 0.5);
    int32_t deci, level;

    if (mv < 0) mv = 0;
    if (mv > 5000) mv = 5000;

    deci = (mv + 50) / 100;   /* deci-volts, rounded to 0.1 V */
    level = (mv - 2200) * 100 / 1300; /* 2.2 V (SSD1619A VCI min) .. 3.5 V (nRF52 VDD headroom) */
    if (level < 0) level = 0;
    if (level > 100) level = 100;
    if (level == 0 && mv > 2900) level = 1;

    GFX_setCursor(gfx, x - 26, y + 9);
    //    GFX_setCursor(gfx, x - 38, y + 9);
    GFX_setFont(gfx, u8g2_font_wqy9_t_lunar);
    //	    GFX_setFont(gfx, u8g2_font_wqy12_t_lunar);
    GFX_printf(gfx, "%d.%dV", (int)(deci / 10), (int)(deci % 10));
    GFX_fillRect(gfx, x, y, 20, 10, GFX_WHITE);
    GFX_drawRect(gfx, x, y, 20, 10, GFX_BLACK);
    GFX_fillRect(gfx, x + 20, y + 4, 2, 2, GFX_BLACK);
    GFX_fillRect(gfx, x + 2, y + 2, 16 * level / 100, 6, GFX_BLACK);
}
////////////////////////////////////////////////

static void DrawTemperature(Adafruit_GFX *gfx, int16_t x, int16_t y, int8_t temp)
{
    GFX_setCursor(gfx, x, y);
        GFX_setFont(gfx, u8g2_font_wqy9_t_lunar);
   // GFX_setFont(gfx, u8g2_font_wqy12_t_lunar);
    GFX_printf(gfx, "%d℃", temp);
}

static void __attribute__((unused)) DrawDate(Adafruit_GFX *gfx, int16_t x, int16_t y, tm_t *tm)
{
    GFX_setCursor(gfx, x, y);
    GFX_printf_styled(gfx, GFX_RED, GFX_WHITE, u8g2_font_helvB14_tn, "%d-%d", tm->tm_year + YEAR0, tm->tm_mon + 1);

    //    GFX_setCursor(gfx, x, y-48);
    //    GFX_printf_styled(gfx, GFX_RED, GFX_WHITE, u8g2_font_helvB18_tn, "%2d", tm->tm_mday);

    if (tm->tm_mday > 9)

        Draw7Number(gfx, tm->tm_mday, x, y - 72 - 16, 3, GFX_BLACK, GFX_WHITE, 2);
    else

        Draw7Number(gfx, tm->tm_mday, x + 16, y - 72 - 16, 3, GFX_BLACK, GFX_WHITE, 1);

    //    GFX_printf_styled(gfx, GFX_BLACK, GFX_WHITE, u8g2_font_wqy9_t_lunar, "年");
    ////    GFX_printf_styled(gfx, GFX_BLACK, GFX_WHITE, u8g2_font_wqy12_t_lunar, "年");
    //    GFX_printf_styled(gfx, GFX_RED, GFX_WHITE, u8g2_font_helvB14_tn, "%02d", tm->tm_mon + 1);
    //    GFX_printf_styled(gfx, GFX_BLACK, GFX_WHITE, u8g2_font_wqy9_t_lunar, "月");
    ////    GFX_printf_styled(gfx, GFX_BLACK, GFX_WHITE, u8g2_font_wqy12_t_lunar, "月");
    //    GFX_printf_styled(gfx, GFX_RED, GFX_WHITE, u8g2_font_helvB14_tn, "%02d", tm->tm_mday);
    //    GFX_printf_styled(gfx, GFX_BLACK, GFX_WHITE, u8g2_font_wqy9_t_lunar, "日 ");
    ////	  GFX_printf_styled(gfx, GFX_BLACK, GFX_WHITE, u8g2_font_wqy12_t_lunar, "日 ");
}
static void __attribute__((unused)) DrawCalDate(Adafruit_GFX *gfx, int16_t x, int16_t y, tm_t *tm)
{
    // GFX_setCursor(gfx, x, y);
    // GFX_printf_styled(gfx, GFX_RED, GFX_WHITE, u8g2_font_helvB18_tn, "%d", tm->tm_year + YEAR0);
    // GFX_printf_styled(gfx, GFX_BLACK, GFX_WHITE, u8g2_font_wqy12_t_lunar, "年");
    // GFX_printf_styled(gfx, GFX_RED, GFX_WHITE, u8g2_font_helvB18_tn, "%02d", tm->tm_mon + 1);
    // GFX_printf_styled(gfx, GFX_BLACK, GFX_WHITE, u8g2_font_wqy12_t_lunar, "月");
    // GFX_printf_styled(gfx, GFX_RED, GFX_WHITE, u8g2_font_helvB18_tn, "%02d", tm->tm_mday);
    // GFX_printf_styled(gfx, GFX_BLACK, GFX_WHITE, u8g2_font_wqy12_t_lunar, "日 ");

    GFX_setCursor(gfx, x, y);
    GFX_printf_styled(gfx, GFX_RED, GFX_WHITE, u8g2_font_helvB14_tn, "%d-%d", tm->tm_year + YEAR0, tm->tm_mon + 1);

    //    GFX_setCursor(gfx, x, y-48);
    //    GFX_printf_styled(gfx, GFX_RED, GFX_WHITE, u8g2_font_helvB18_tn, "%2d", tm->tm_mday);

    if (tm->tm_mday > 9)

        Draw7Number(gfx, tm->tm_mday, x, y - 72 - 8, 3, GFX_BLACK, GFX_WHITE, 2);
    else

        Draw7Number(gfx, tm->tm_mday, x + 16, y - 72 - 8, 3, GFX_BLACK, GFX_WHITE, 1);
}
static void __attribute__((unused)) DrawDateHeader(Adafruit_GFX *gfx, int16_t x, int16_t y, tm_t *tm, struct Lunar_Date *Lunar, gui_data_t *data)
{
    // DrawDate(gfx, x, y, tm);
    DrawCalDate(gfx, x, y, tm);

    GFX_setFont(gfx, u8g2_font_wqy9_t_lunar);

    //
    //    GFX_printf(gfx, "星期%s", Lunar_DayString[tm->tm_wday]);

    //       GFX_setCursor(gfx, x + 270, y);

    DrawBattery(gfx, 224, 0, data->voltage);

    GFX_drawFastVLine(gfx, 224 - 46, 24, 152 - 24, GFX_RED);

    GFX_setCursor(gfx, x, y + 12);
    GFX_printf(gfx, "%s%s%s", Lunar_MonthLeapString[Lunar->IsLeap], Lunar_MonthString[Lunar->Month],
               Lunar_DateString[Lunar->Date]);

    GFX_setCursor(gfx, x, y + 12 + 14);
    GFX_setTextColor(gfx, GFX_RED, GFX_WHITE);
    GFX_printf(gfx, "%s%s%s", Lunar_StemStrig[LUNAR_GetStem(Lunar)],
               Lunar_BranchStrig[LUNAR_GetBranch(Lunar)], Lunar_ZodiacString[LUNAR_GetZodiac(Lunar)]);
    GFX_setTextColor(gfx, GFX_BLACK, GFX_WHITE);
    GFX_printf(gfx, "年");
}

static void __attribute__((unused)) DrawWeekHeader(Adafruit_GFX *gfx, int16_t x, int16_t y)
{
    GFX_fillRect(gfx, x, y, 128 + 24 + 24, 16, GFX_RED);
    GFX_fillRect(gfx, x + 24, y, 128, 16, GFX_BLACK);
    GFX_setFont(gfx, u8g2_font_wqy9_t_lunar);
    for (int i = 0; i < 7; i++)
    {
        GFX_setTextColor(gfx, GFX_WHITE, (i > 0 && i < 6) ? GFX_BLACK : GFX_RED);
        //        GFX_setCursor(gfx, x + 15 + i * 55, y + 16);
        // GFX_setCursor(gfx, x + 8 + i * 32, y + 16);
        GFX_setCursor(gfx, x + 4 + i * 32, y + 12);
        GFX_printf(gfx, "%s", Lunar_DayString[i]);
    }
}

static void __attribute__((unused)) DrawMonthDays(Adafruit_GFX *gfx, tm_t *tm, struct Lunar_Date *Lunar)
{
    uint8_t firstDayWeek = get_first_day_week(tm->tm_year + YEAR0, tm->tm_mon + 1);
    uint8_t monthMaxDays = thisMonthMaxDays(tm->tm_year + YEAR0, tm->tm_mon + 1);

    for (uint8_t i = 0; i < monthMaxDays; i++)
    {
        uint8_t day = i + 1;

        int16_t week = (firstDayWeek + i) % 7;
        bool weekend = (week == 0) || (week == 6);

        // int16_t x = 0 + week * 32;
        int16_t x = 0 + week * 32;
        //        int16_t y = (monthDayRows > 5 ? 69 : 72) + (firstDayWeek + i) / 7 * (monthDayRows > 5 ? 39 : 48);

        // int16_t y = 26 + (firstDayWeek + i) / 7 * 26;
        int16_t y = 22 + (firstDayWeek + i) / 7 * 22;

        // if (y > 128)
        // {
        //     // y = 26 + (firstDayWeek + 0) / 7 * 26;
        //        y = 26 + (firstDayWeek + 0) / 7 * 18;
        // }

        if (day == tm->tm_mday)
        {
            //            GFX_fillCircle(gfx, x + 11, y + (monthDayRows > 5 ? 10 : 12), 22, GFX_RED);

            GFX_fillCircle(gfx, x + 10, y + 4, 12, GFX_RED);
            // GFX_fillRect(gfx, x - 8, y - 4, 36, 26, GFX_RED);

            GFX_setTextColor(gfx, GFX_WHITE, GFX_RED);
        }
        else
        {
            GFX_setTextColor(gfx, weekend ? GFX_RED : GFX_BLACK, GFX_WHITE);
        }

        //        GFX_setFont(gfx, u8g2_font_helvB14_tn);
        GFX_setFont(gfx, u8g2_font_helvB14_tn);

        GFX_setCursor(gfx, x + (day < 10 ? 6 : 2), y + 10);
        GFX_printf(gfx, "%d", day);

        // GFX_setFont(gfx, u8g2_font_wqy9B_t_lunar);
        // //        GFX_setFont(gfx, u8g2_font_wqy12_t_lunar);
        // LUNAR_SolarToLunar(Lunar, year, month, day);

        // char festival[10] = {0};
        // if (GetFestival(year, month, day, week, Lunar, festival))
        // {
        //     if (day != tm->tm_mday)
        //         GFX_setTextColor(gfx, GFX_RED, GFX_WHITE);
        //     //            GFX_setCursor(gfx, strlen(festival) > 6 ? x - 6 : x, y + 24);
        //     GFX_setCursor(gfx, strlen(festival) > 6 ? x - 6 : x, y + 20);
        //     GFX_printf(gfx, "%s", festival);
        // }
        // else
        // {
        //     //        GFX_setCursor(gfx, x, y + 24);
        //     GFX_setCursor(gfx, x, y + 20);

        //     if (Lunar->Date == 1)
        //         GFX_printf(gfx, "%s", Lunar_MonthString[Lunar->Month]);
        //     else
        //         GFX_printf(gfx, "%s", Lunar_DateString[Lunar->Date]);
        // }

        //        bool work = false;
        //        if (year == HOLIDAY_YEAR && GetHoliday(month, day, &work)) {
        //            if (day == tm->tm_mday) {
        //                GFX_fillCircle(gfx, x + 30, y + 1, 8, GFX_WHITE);
        //                GFX_drawCircle(gfx, x + 30, y + 1, 8, GFX_RED);
        //            }
        //            GFX_setTextColor(gfx, work ? GFX_BLACK : GFX_RED, GFX_WHITE);
        //            GFX_setCursor(gfx, x + 25, y + 6);
        //            GFX_printf(gfx, "%s", work ? "班" : "休");
        //    }
    }
}

/* ---------------- 2.9" calendar page (C2 layout) ----------------
   296x128 logical: a 7x33 px month grid on the left (x 0..230) and a today
   panel on the right (x 231..295).  The weekday header is an inverted band
   (Sunday and Saturday cells red, the rest black). */

#define CAL_CELL_W  (33)
#define CAL_GRID_Y  (14)
#define CAL_PANEL_X (231)
#define SMALL_GLYPH_W 8
#ifndef CAL_DAY_H
#define CAL_DAY_H   24        /* panel big-day height: 22 or 24 (both rendered) */
#endif
/* Panel rows: wqy9 ink is 11 rows tall (baseline-10..baseline), so with an
   equal 4 px gap between neighbouring ink boxes the span 11..124 (h=24) or
   11..122 (h=22) divides exactly: 11 + (11+h+11*5) + 6*4 + 10 - 1. */
#if (CAL_DAY_H == 24)
#define P_ROW_YEAR    (21)
#define P_ROW_DAY_TOP (26)
#define P_ROW_WEEK    (64)
#define P_ROW_GANZHI  (79)
#define P_ROW_LUNAR   (94)
#define P_ROW_TERM    (109)
#define P_ROW_MAC     (124)
#elif (CAL_DAY_H == 22)
#define P_ROW_YEAR    (21)
#define P_ROW_DAY_TOP (26)
#define P_ROW_WEEK    (62)
#define P_ROW_GANZHI  (77)
#define P_ROW_LUNAR   (92)
#define P_ROW_TERM    (107)
#define P_ROW_MAC     (122)
#else
#error "CAL_DAY_H must be 22 or 24"
#endif
#ifndef CAL_PANEL_TAG
#define CAL_PANEL_TAG 1       /* 1 = D2: append ·休/·班 to the panel weekday line;
                                 0 = D1 (build with -DCAL_PANEL_TAG=0) */
#endif

/* 8x8 pixel glyphs: Fusion Pixel 8px proportional (zh_hans), SIL OFL 1.1.
   Subset: lunar month/day names, the 24 solar terms and the 休/班 badges. */
typedef struct {
    uint16_t cp;
    uint8_t  adv;
    uint8_t  bm[8];
} small_glyph_t;

static const small_glyph_t k_small_glyphs[] = {
    {0x4E00, 8, {0x00, 0x00, 0x00, 0xFE, 0x00, 0x00, 0x00, 0x00}}, /* 一 */
    {0x4E03, 8, {0x20, 0x20, 0x2E, 0xF0, 0x20, 0x22, 0x1E, 0x00}}, /* 七 */
    {0x4E09, 8, {0x7C, 0x00, 0x00, 0x38, 0x00, 0x00, 0xFE, 0x00}}, /* 三 */
    {0x4E5D, 8, {0x20, 0xF8, 0x28, 0x28, 0x48, 0x4A, 0x8E, 0x00}}, /* 九 */
    {0x4E8C, 8, {0x00, 0x7C, 0x00, 0x00, 0x00, 0xFE, 0x00, 0x00}}, /* 二 */
    {0x4E94, 8, {0x7C, 0x10, 0x10, 0x7C, 0x24, 0x24, 0xFE, 0x00}}, /* 五 */
    {0x4F11, 8, {0x28, 0x7E, 0xC8, 0x5C, 0x5C, 0x6A, 0x48, 0x00}}, /* 休 */
    {0x516B, 8, {0x28, 0x28, 0x28, 0x28, 0x44, 0x44, 0x82, 0x00}}, /* 八 */
    {0x516D, 8, {0x10, 0xFE, 0x00, 0x28, 0x28, 0x44, 0x82, 0x00}}, /* 六 */
    {0x51AC, 8, {0x18, 0x68, 0x10, 0x28, 0xD6, 0x30, 0x0C, 0x00}}, /* 冬 */
    {0x5206, 8, {0x28, 0x28, 0x44, 0xBE, 0x14, 0x24, 0xCC, 0x00}}, /* 分 */
    {0x521D, 8, {0x5E, 0xEA, 0x2A, 0x4A, 0xEA, 0x6A, 0x56, 0x00}}, /* 初 */
    {0x5341, 8, {0x10, 0x10, 0xFE, 0x10, 0x10, 0x10, 0x10, 0x00}}, /* 十 */
    {0x56DB, 8, {0xFE, 0xAA, 0xAA, 0xAE, 0xC2, 0x82, 0xFE, 0x00}}, /* 四 */
    {0x5904, 8, {0x44, 0x74, 0x56, 0xD4, 0x24, 0x50, 0x8E, 0x00}}, /* 处 */
    {0x590F, 8, {0xFE, 0x38, 0x38, 0x38, 0x68, 0x10, 0xEE, 0x00}}, /* 夏 */
    {0x5927, 8, {0x10, 0x10, 0xFE, 0x10, 0x10, 0x28, 0xC6, 0x00}}, /* 大 */
    {0x5BD2, 8, {0x10, 0xFE, 0xAA, 0x7C, 0x7C, 0xB2, 0x08, 0x00}}, /* 寒 */
    {0x5C0F, 8, {0x10, 0x10, 0x54, 0x52, 0x92, 0x10, 0x30, 0x00}}, /* 小 */
    {0x5EFF, 8, {0x44, 0x44, 0xFE, 0x44, 0x44, 0x44, 0x7C, 0x00}}, /* 廿 */
    {0x60CA, 8, {0x48, 0xFE, 0xD4, 0x5C, 0x48, 0x6A, 0x58, 0x00}}, /* 惊 */
    {0x660E, 8, {0xEE, 0xAA, 0xEE, 0xAA, 0xEE, 0x12, 0x26, 0x00}}, /* 明 */
    {0x6625, 8, {0x10, 0x7C, 0x38, 0xFE, 0x44, 0xBA, 0x38, 0x00}}, /* 春 */
    {0x6691, 8, {0x7C, 0x44, 0x7C, 0x38, 0xFE, 0x34, 0xDC, 0x00}}, /* 暑 */
    {0x6708, 8, {0x3E, 0x22, 0x3E, 0x22, 0x3E, 0x42, 0x86, 0x00}}, /* 月 */
    {0x6B63, 8, {0xFE, 0x10, 0x10, 0x5C, 0x50, 0x50, 0xFE, 0x00}}, /* 正 */
    {0x6C34, 8, {0x10, 0x12, 0xF4, 0x38, 0x54, 0x92, 0x30, 0x00}}, /* 水 */
    {0x6E05, 8, {0x88, 0x1C, 0x88, 0x3E, 0x94, 0x9C, 0x94, 0x00}}, /* 清 */
    {0x6EE1, 8, {0x94, 0x3E, 0x94, 0x3E, 0xAA, 0xBE, 0xAA, 0x00}}, /* 满 */
    {0x73ED, 8, {0xE6, 0x4C, 0x6C, 0xEE, 0x4C, 0xD4, 0x2E, 0x00}}, /* 班 */
    {0x767D, 8, {0x10, 0x7E, 0x42, 0x7E, 0x42, 0x42, 0x7E, 0x00}}, /* 白 */
    {0x79CB, 8, {0xC8, 0x48, 0xEA, 0x6C, 0xC8, 0xD4, 0x62, 0x00}}, /* 秋 */
    {0x79CD, 8, {0xC8, 0x7E, 0xEA, 0x6A, 0xFE, 0xC8, 0x48, 0x00}}, /* 种 */
    {0x7ACB, 8, {0x10, 0xFE, 0x00, 0x24, 0x24, 0x08, 0xFE, 0x00}}, /* 立 */
    {0x814A, 8, {0xEA, 0xBE, 0xEA, 0xBE, 0xEE, 0xAA, 0xAE, 0x00}}, /* 腊 */
    {0x81F3, 8, {0xFE, 0x28, 0x74, 0x10, 0x7C, 0x10, 0xFE, 0x00}}, /* 至 */
    {0x86F0, 8, {0x48, 0xDC, 0x4C, 0xD6, 0x38, 0x3C, 0xFA, 0x00}}, /* 蛰 */
    {0x8C37, 8, {0x28, 0x44, 0x10, 0x28, 0xC6, 0x38, 0x38, 0x00}}, /* 谷 */
    {0x95F0, 8, {0xBE, 0x02, 0xBA, 0x92, 0xBA, 0x92, 0xBA, 0x00}}, /* 闰 */
    {0x964D, 8, {0xCC, 0xD4, 0x88, 0xF6, 0xDC, 0xBE, 0x84, 0x00}}, /* 降 */
    {0x96E8, 8, {0xFE, 0x10, 0xFE, 0x92, 0xB6, 0x92, 0xB6, 0x00}}, /* 雨 */
    {0x96EA, 8, {0x38, 0xFE, 0xB6, 0x00, 0x7C, 0x04, 0x7C, 0x00}}, /* 雪 */
    {0x971C, 8, {0x38, 0xFE, 0xB6, 0x2E, 0xFA, 0x7A, 0xAE, 0x00}}, /* 霜 */
    {0x9732, 8, {0x38, 0xFE, 0xB6, 0xEA, 0xA4, 0x5A, 0xEE, 0x00}}, /* 露 */
};

static const small_glyph_t *SmallGlyphFind(uint32_t cp)
{
    for (uint8_t i = 0; i < sizeof(k_small_glyphs) / sizeof(k_small_glyphs[0]); i++)
        if (k_small_glyphs[i].cp == cp) return &k_small_glyphs[i];
    return NULL;
}

static uint32_t SmallUtf8Next(const char **ps)
{
    const unsigned char *s = (const unsigned char *)*ps;
    uint32_t cp;
    uint8_t len;

    if (s[0] < 0x80) { cp = s[0]; len = 1; }
    else if ((s[0] & 0xE0) == 0xC0) { cp = s[0] & 0x1F; len = 2; }
    else if ((s[0] & 0xF0) == 0xE0) { cp = s[0] & 0x0F; len = 3; }
    else { cp = s[0] & 0x07; len = 4; }
    for (uint8_t i = 1; i < len && s[i]; i++) cp = (cp << 6) | (s[i] & 0x3F);
    *ps += len;
    return cp;
}

static void DrawSmallGlyph(Adafruit_GFX *gfx, int16_t x, int16_t y,
                           const small_glyph_t *g, uint16_t color)
{
    for (int8_t r = 0; r < 8; r++) {
        uint8_t bits = g->bm[r];
        for (int8_t c = 0; c < g->adv; c++)
            if (bits & (0x80 >> c)) GFX_drawPixel(gfx, x + c, y + r, color);
    }
}

static void DrawSmallText(Adafruit_GFX *gfx, int16_t x, int16_t y, const char *s, uint16_t color)
{
    while (*s) {
        const small_glyph_t *g = SmallGlyphFind(SmallUtf8Next(&s));
        if (!g) continue;
        DrawSmallGlyph(gfx, x, y, g, color);
        x += (int16_t)g->adv;
    }
}

/* Two 8 px glyphs stacked without leading (16 px total). */
static void DrawCellVText(Adafruit_GFX *gfx, int16_t x, int16_t y, const char *s, uint16_t color)
{
    for (int8_t k = 0; k < 2 && *s; k++) {
        const small_glyph_t *g = SmallGlyphFind(SmallUtf8Next(&s));
        if (!g) continue;
        DrawSmallGlyph(gfx, x, y + k * 8, g, color);
    }
}

/* statutory holidays (休) and make-up work days (班), from the two holiday
   APIs cached in archive/holidays/.  1 = 休, 2 = 班, 0 = nothing. */
/* dates: 2026-2027 statutory holidays (1) and make-up workdays (2).
   Source: timor.tech/api/holiday/year/{Y}; cross-checked with jiejiariapi.com. */
typedef struct {
    uint16_t y;
    uint8_t  m, d, kind;
} holiday_mark_t;

static const holiday_mark_t k_holidays[] = {
    {2026, 1, 1, 1},
    {2026, 1, 2, 1},
    {2026, 1, 3, 1},
    {2026, 1, 4, 2},
    {2026, 2, 14, 2},
    {2026, 2, 15, 1},
    {2026, 2, 16, 1},
    {2026, 2, 17, 1},
    {2026, 2, 18, 1},
    {2026, 2, 19, 1},
    {2026, 2, 20, 1},
    {2026, 2, 21, 1},
    {2026, 2, 22, 1},
    {2026, 2, 23, 1},
    {2026, 2, 28, 2},
    {2026, 4, 4, 1},
    {2026, 4, 5, 1},
    {2026, 4, 6, 1},
    {2026, 5, 1, 1},
    {2026, 5, 2, 1},
    {2026, 5, 3, 1},
    {2026, 5, 4, 1},
    {2026, 5, 5, 1},
    {2026, 5, 9, 2},
    {2026, 6, 19, 1},
    {2026, 6, 20, 1},
    {2026, 6, 21, 1},
    {2026, 9, 20, 2},
    {2026, 9, 25, 1},
    {2026, 9, 26, 1},
    {2026, 9, 27, 1},
    {2026, 10, 1, 1},
    {2026, 10, 2, 1},
    {2026, 10, 3, 1},
    {2026, 10, 4, 1},
    {2026, 10, 5, 1},
    {2026, 10, 6, 1},
    {2026, 10, 7, 1},
    {2026, 10, 10, 2},
    {2027, 1, 1, 1},
    {2027, 1, 2, 1},
    {2027, 1, 3, 1},
    {2027, 1, 31, 2},
    {2027, 2, 5, 1},
    {2027, 2, 6, 1},
    {2027, 2, 7, 1},
    {2027, 2, 8, 1},
    {2027, 2, 9, 1},
    {2027, 2, 10, 1},
    {2027, 2, 11, 1},
    {2027, 2, 12, 1},
    {2027, 2, 13, 1},
    {2027, 2, 14, 2},
    {2027, 4, 3, 1},
    {2027, 4, 4, 1},
    {2027, 4, 5, 1},
    {2027, 5, 1, 1},
    {2027, 5, 2, 1},
    {2027, 5, 3, 1},
    {2027, 5, 4, 1},
    {2027, 5, 5, 1},
    {2027, 5, 8, 2},
    {2027, 6, 9, 1},
    {2027, 9, 15, 1},
    {2027, 9, 26, 2},
    {2027, 10, 1, 1},
    {2027, 10, 2, 1},
    {2027, 10, 3, 1},
    {2027, 10, 4, 1},
    {2027, 10, 5, 1},
    {2027, 10, 6, 1},
    {2027, 10, 7, 1},
    {2027, 10, 9, 2},
};

static uint8_t HolidayMark(uint16_t year, uint8_t mon, uint8_t day)
{
    for (uint8_t i = 0; i < sizeof(k_holidays) / sizeof(k_holidays[0]); i++)
        if (k_holidays[i].y == year && k_holidays[i].m == mon && k_holidays[i].d == day)
            return k_holidays[i].kind;
    return 0;
}

/* Solar term wins over the lunar day; lunar day 1 shows the lunar month. */
static const char *CalendarCellText(uint16_t year, uint8_t mon, uint8_t day,
                                    struct Lunar_Date *lun, bool *is_term)
{
    uint8_t jq_date = 0;

    *is_term = false;
    if (GetJieQi(year, mon, day, &jq_date) && jq_date == day) {
        uint8_t jq = (uint8_t)((mon - 1) * 2 + (day >= 15));
        *is_term = true;
        return JieQiStr[jq];
    }

    LUNAR_SolarToLunar(lun, year, mon, day);
    if (lun->Date == 1) {
        return lun->IsLeap ? "闰月" : Lunar_MonthString[lun->Month];
    }
    return Lunar_DateString[lun->Date];
}

/* 24 px high seven-segment day number with 3 px strokes and a 4 px gap
   between the two digits; the whole pair stays centred on x. */
static void DrawTodayNumber(Adafruit_GFX *gfx, uint8_t day, int16_t x, int16_t y)
{
    static const uint8_t nums[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66,
                                     0x6D, 0x7D, 0x07, 0x7F, 0x6F};
    const uint8_t t = 3;
    const int16_t gap = 4;
    uint8_t h = CAL_DAY_H;
    int16_t L1 = (int16_t)((h - 3 * t) / 2);     /* upper vertical run */
    int16_t L2 = (int16_t)(h - 3 * t - L1);      /* lower vertical run */
    int16_t w = (int16_t)(h / 2 + 3);            /* digit width */
    int16_t Lh = (int16_t)(w - 2 * t);           /* horizontal bar length */
    uint8_t nD = (day > 9) ? 2 : 1;
    int16_t total = (int16_t)(nD * w + (nD - 1) * gap);
    int16_t px = (int16_t)(x - total / 2), py = y;
    uint8_t k;

    for (k = 0; k < nD; k++, px += w + gap) {
        uint8_t d = (uint8_t)((day / (nD == 2 && k == 0 ? 10 : 1)) % 10);
        uint8_t bits = nums[d];
        int16_t r[7][4] = {
            {px + t, py, Lh, t},                          /* a */
            {px + w - t, py + t, t, L1},                  /* b */
            {px + w - t, py + t + L1 + t, t, L2},         /* c */
            {px + t, py + h - t, Lh, t},                  /* d */
            {px, py + t + L1 + t, t, L2},                 /* e */
            {px, py + t, t, L1},                          /* f */
            {px + t, py + t + L1, Lh, t},                 /* g */
        };
        uint8_t j;
        for (j = 0; j < 7; j++)
            GFX_fillRect(gfx, r[j][0], r[j][1], r[j][2], r[j][3],
                         (bits & (1u << j)) ? GFX_BLACK : GFX_WHITE);
    }
}

/* 休/班 marker: a 5x5 rounded dot (red for holiday, black for workday) in the
   cell's top-left corner, biting 2 px of the number's top-left corner.  On the
   inverted today cell the red dot gets a 1 px white ring and the workday dot
   turns white, so both read on black. */
static void DrawDot5(Adafruit_GFX *gfx, int16_t x, int16_t y, uint16_t c)
{
    GFX_fillRect(gfx, x + 1, y, 3, 1, c);
    GFX_fillRect(gfx, x, y + 1, 5, 3, c);
    GFX_fillRect(gfx, x + 1, y + 4, 3, 1, c);
}

static void DrawDot7(Adafruit_GFX *gfx, int16_t x, int16_t y, uint16_t c)
{
    GFX_fillRect(gfx, x + 2, y, 3, 1, c);
    GFX_fillRect(gfx, x + 1, y + 1, 5, 1, c);
    GFX_fillRect(gfx, x, y + 2, 7, 3, c);
    GFX_fillRect(gfx, x + 1, y + 5, 5, 1, c);
    GFX_fillRect(gfx, x + 2, y + 6, 3, 1, c);
}

static void DrawHolidayDot(Adafruit_GFX *gfx, int16_t x, int16_t y, uint8_t kind, bool inverted, bool plate_red)
{
    if (!inverted) {
        /* a white ring separates the dot from the digit it bites; no coloured
           ring here (black/red rings read wrong at 1:1) */
        DrawDot7(gfx, (int16_t)(x - 1), (int16_t)(y - 1), GFX_WHITE);
        DrawDot5(gfx, x, y, (kind == 1) ? GFX_RED : GFX_BLACK);
    } else if (kind == 1) {
        if (plate_red) {
            DrawDot5(gfx, x, y, GFX_WHITE);
        } else {
            DrawDot7(gfx, (int16_t)(x - 1), (int16_t)(y - 1), GFX_WHITE);
            DrawDot5(gfx, x, y, GFX_RED);
        }
    } else {
        if (plate_red) {
            DrawDot7(gfx, (int16_t)(x - 1), (int16_t)(y - 1), GFX_WHITE);
            DrawDot5(gfx, x, y, GFX_BLACK);
        } else {
            DrawDot5(gfx, x, y, GFX_WHITE);
        }
    }
}

static void DrawCalendar(Adafruit_GFX *gfx, tm_t *tm, struct Lunar_Date *Lunar, gui_data_t *data)
{
    uint16_t year = tm->tm_year + YEAR0;
    uint8_t mon = tm->tm_mon + 1;
    uint8_t first = get_first_day_week(year, mon);
    uint8_t maxd = thisMonthMaxDays(year, mon);
    uint8_t rows = (uint8_t)((first + maxd + 6) / 7);
    int16_t cell_h = (int16_t)((128 - CAL_GRID_Y) / rows);
    int16_t num_box, group_w, group_x;
    uint8_t today_mark = HolidayMark(year, mon, tm->tm_mday);

    (void)Lunar;
    (void)today_mark;      /* only read when CAL_PANEL_TAG is on */

    GFX_setFont(gfx, u8g2_font_helvB14_tn);
    num_box = (int16_t)GFX_getUTF8Width(gfx, "00");   /* unit digits share it */
    group_w = (int16_t)(num_box + 2 + SMALL_GLYPH_W);
    group_x = (int16_t)((CAL_CELL_W - group_w + 1) / 2);

    /* weekday header: inverted band, 日/六 cells red, the rest black */
    GFX_setFont(gfx, u8g2_font_wqy9_t_lunar);
    for (uint8_t i = 0; i < 7; i++) {
        bool wk = (i == 0 || i == 6);
        GFX_fillRect(gfx, i * CAL_CELL_W, 0, CAL_CELL_W, CAL_GRID_Y, wk ? GFX_RED : GFX_BLACK);
        GFX_setTextColor(gfx, GFX_WHITE, wk ? GFX_RED : GFX_BLACK);
        GFX_setCursor(gfx, i * CAL_CELL_W + 11, CAL_GRID_Y - 2);
        GFX_printf(gfx, "%s", Lunar_DayString[i]);
    }

    for (uint8_t d = 1; d <= maxd; d++) {
        uint8_t col = (first + d - 1) % 7;
        uint8_t row = (first + d - 1) / 7;
        int16_t x = col * CAL_CELL_W;
        int16_t y = CAL_GRID_Y + row * cell_h;
        bool weekend = (col == 0 || col == 6);
        bool today = (d == tm->tm_mday);
        struct Lunar_Date lun;
        bool is_term;
        const char *vt = CalendarCellText(year, mon, d, &lun, &is_term);
        uint8_t hol = HolidayMark(year, mon, d);
        int16_t top = (int16_t)(y + (cell_h - 16) / 2);
        int16_t yd = (int16_t)(top + 14);                 /* digit ink top+1..+13 */
        int16_t nw;
        int16_t num_x;
        char num[4];

        if (today) GFX_fillRect(gfx, x, y, CAL_CELL_W, cell_h - 1, weekend ? GFX_RED : GFX_BLACK);

        /* number stays centred and the vertical lunar/term column is always
           drawn; the 休/班 dot bites the number's top-left corner afterwards */
        num_x = (int16_t)(x + group_x);

        snprintf(num, sizeof(num), "%d", d);
        GFX_setFont(gfx, u8g2_font_helvB14_tn);
        nw = (int16_t)GFX_getUTF8Width(gfx, num);
        GFX_setTextColor(gfx, today ? GFX_WHITE : (weekend ? GFX_RED : GFX_BLACK),
                         today ? (weekend ? GFX_RED : GFX_BLACK) : GFX_WHITE);
        GFX_setCursor(gfx, num_x + (num_box - nw) / 2, yd);
        GFX_printf(gfx, "%s", num);

        if (vt)
            DrawCellVText(gfx, x + group_x + num_box + 2, top, vt,
                          today ? GFX_WHITE : (is_term ? GFX_RED : GFX_BLACK));

        if (hol) {
            /* the dot hangs on the number's own top-left ink corner and bites
               it by 3 px, so it reads as a mark of this date instead of a
               floating badge; row 0 is clamped so its white ring never bites
               the header of a 6 row month */
            int16_t ink_x = (int16_t)(num_x + (num_box - nw) / 2);
            int16_t ink_y = (int16_t)(yd - 13);
            int16_t dx = (int16_t)(ink_x - 3);
            int16_t dy = (int16_t)(ink_y - 2);
            if (dy < CAL_GRID_Y + 1) dy = CAL_GRID_Y + 1;
            DrawHolidayDot(gfx, dx, dy, hol, today, weekend);
        }
    }

    /* today panel: the battery icon + voltage sit in the top right corner and
       are not part of the equal-gap queue.  The seven rows below (year-month,
       big day, weekday [+ 休/班 plate], ganzhi, lunar, solar-term countdown,
       MAC) use one identical 4 px gap between neighbouring ink boxes. */
    GFX_drawFastVLine(gfx, CAL_PANEL_X, 0, 128, GFX_BLACK);

    GFX_setFont(gfx, u8g2_font_wqy9_t_lunar);
    GFX_setTextColor(gfx, GFX_BLACK, GFX_WHITE);
    DrawBattery(gfx, 272, 0, data->voltage);

    GFX_setCursor(gfx, CAL_PANEL_X + 2, P_ROW_YEAR);
    GFX_printf(gfx, "%d年%d月", year, mon);

    DrawTodayNumber(gfx, (uint8_t)tm->tm_mday, CAL_PANEL_X + 32, P_ROW_DAY_TOP);

    GFX_setFont(gfx, u8g2_font_wqy9_t_lunar);
    GFX_setTextColor(gfx, GFX_BLACK, GFX_WHITE);
    GFX_setCursor(gfx, CAL_PANEL_X + 2, P_ROW_WEEK);
    GFX_printf(gfx, "星期%s", Lunar_DayString[tm->tm_wday]);
#if CAL_PANEL_TAG
    if (today_mark) {
        /* inverted 10x10 plate, 8 px glyph inside 1 px margins, 4 px after the
           weekday text */
        char wd[16];
        int16_t dx;
        snprintf(wd, sizeof(wd), "星期%s", Lunar_DayString[tm->tm_wday]);
        dx = (int16_t)(CAL_PANEL_X + 2 + GFX_getUTF8Width(gfx, wd) + 4);
        GFX_fillRect(gfx, dx, (int16_t)(P_ROW_WEEK - 9), 10, 10,
                     (today_mark == 1) ? GFX_RED : GFX_BLACK);
        DrawSmallText(gfx, (int16_t)(dx + 1), (int16_t)(P_ROW_WEEK - 8),
                      (today_mark == 1) ? "休" : "班", GFX_WHITE);
    }
#endif

    GFX_setCursor(gfx, CAL_PANEL_X + 2, P_ROW_GANZHI);
    GFX_setTextColor(gfx, GFX_RED, GFX_WHITE);
    GFX_printf(gfx, "%s%s%s年", Lunar_StemStrig[LUNAR_GetStem(Lunar)],
               Lunar_BranchStrig[LUNAR_GetBranch(Lunar)], Lunar_ZodiacString[LUNAR_GetZodiac(Lunar)]);

    GFX_setTextColor(gfx, GFX_BLACK, GFX_WHITE);
    GFX_setCursor(gfx, CAL_PANEL_X + 2, P_ROW_LUNAR);
    GFX_printf(gfx, "%s%s%s", Lunar_MonthLeapString[Lunar->IsLeap], Lunar_MonthString[Lunar->Month],
               Lunar_DateString[Lunar->Date]);

    GFX_setTextColor(gfx, GFX_BLACK, GFX_WHITE);
    GFX_setCursor(gfx, CAL_PANEL_X + 2, P_ROW_TERM);
    {
        uint8_t jq_day = 0;
        uint8_t jq = GetJieQiStr(year, mon, tm->tm_mday, &jq_day);
        if (jq_day == 0)
            GFX_printf(gfx, "%s", JieQiStr[jq % 24]);
        else
            GFX_printf(gfx, "离%s%d天", JieQiStr[jq % 24], jq_day);
    }

    /* MAC tail, same string as the BLE advertising name */
    {
        char mac[8];
        snprintf(mac, sizeof(mac), "[%s]", data->mac_tail);
        GFX_setCursor(gfx, 296 - 2 - (int16_t)GFX_getUTF8Width(gfx, mac), P_ROW_MAC);
        GFX_printf(gfx, "%s", mac);
    }
}

static void DrawTime(Adafruit_GFX *gfx, tm_t *tm, int16_t x, int16_t y, uint16_t cS, uint16_t nD)
{
    Draw7Number(gfx, tm->tm_hour, x, y, cS, GFX_BLACK, GFX_WHITE, nD);
    x += (nD * (11 * cS + 2) - 2 * cS) + 2 * cS;
    GFX_fillRect(gfx, x, y + 4.5 * cS + 1, 2 * cS, 2 * cS, GFX_BLACK);
    GFX_fillRect(gfx, x, y + 13.5 * cS + 3, 2 * cS, 2 * cS, GFX_BLACK);
    x += 4 * cS;
    Draw7Number(gfx, tm->tm_min, x, y, cS, GFX_BLACK, GFX_WHITE, nD);
	 // Draw7Number(gfx, tm->tm_sec, x, y, cS, GFX_BLACK, GFX_WHITE, nD);
}

static void DrawBatteryInv(Adafruit_GFX *gfx, int16_t x, int16_t y, float voltage)
{
    int32_t mv = (int32_t)((double)voltage * 1000.0 + 0.5);
    int32_t level;

    if (mv < 0) mv = 0;
    if (mv > 5000) mv = 5000;

    level = (mv - 2200) * 100 / 1300; /* 2.2 V (SSD1619A VCI min) .. 3.5 V (nRF52 VDD headroom) */
    if (level < 0) level = 0;
    if (level > 100) level = 100;
    if (level == 0 && mv > 2900) level = 1;

    GFX_drawRect(gfx, x, y, 20, 10, GFX_WHITE);
    GFX_fillRect(gfx, x + 20, y + 4, 2, 2, GFX_WHITE);
    GFX_fillRect(gfx, x + 2, y + 2, 16 * level / 100, 6, GFX_WHITE);
}

static void DrawClock(Adafruit_GFX *gfx, tm_t *tm, struct Lunar_Date *Lunar, gui_data_t *data)
{
    const int16_t W = data->width;   /* 逻辑宽 296 */
    uint16_t cS = 4;
    uint16_t nD = 2;
    char mac[8];
    uint8_t day = 0;
    uint8_t JQday;
    int32_t mv, deci;

    /* 顶部反色栏：左“日期 + 星期”，右“电压 + 电池”。 */
    GFX_fillRect(gfx, 0, 0, W, 14, GFX_BLACK);
    GFX_setTextColor(gfx, GFX_WHITE, GFX_BLACK);
    GFX_setFont(gfx, u8g2_font_wqy9_t_lunar);
    GFX_setCursor(gfx, 4, 12);
    GFX_printf(gfx, "%d-%02d-%02d 星期%s", tm->tm_year + YEAR0, tm->tm_mon + 1, tm->tm_mday,
               Lunar_DayString[tm->tm_wday]);

    mv = (int32_t)((double)data->voltage * 1000.0 + 0.5);
    if (mv < 0) mv = 0;
    if (mv > 5000) mv = 5000;
    deci = (mv + 50) / 100;
    GFX_setCursor(gfx, 238, 12);
    GFX_printf(gfx, "%d.%dV", (int)(deci / 10), (int)(deci % 10));
    DrawBatteryInv(gfx, 272, 2, data->voltage);

    /* v18 时钟页不设局刷窗口，每次整帧重写；大数字居中（v18 宽 248，x=8→居中 x=24）。 */
    DrawTime(gfx, tm, 48, 24, cS, nD);

    /* 底部一行：干支年 + 农历月日 | 距节气 | 温度 | MAC 后四位。 */
    snprintf(mac, sizeof(mac), "[%s]", data->mac_tail);
    GFX_setTextColor(gfx, GFX_BLACK, GFX_WHITE);
    GFX_setFont(gfx, u8g2_font_wqy9_t_lunar);

    GFX_setCursor(gfx, 6, 126);
    GFX_printf(gfx, "%s%s年", Lunar_StemStrig[LUNAR_GetStem(Lunar)], Lunar_BranchStrig[LUNAR_GetBranch(Lunar)]);

    GFX_setCursor(gfx, 43, 126);
    GFX_printf(gfx, "%s%s%s", Lunar_MonthLeapString[Lunar->IsLeap], Lunar_MonthString[Lunar->Month],
               Lunar_DateString[Lunar->Date]);

    JQday = GetJieQiStr(tm->tm_year + YEAR0, tm->tm_mon + 1, tm->tm_mday, &day);
    GFX_fillRect(gfx, 104, 120, 3, 3, GFX_BLACK);
    GFX_setCursor(gfx, 116, 126);
    if (day == 0) {
        GFX_printf(gfx, "%s", JieQiStr[JQday % 24]);
    } else {
        GFX_printf(gfx, "离%s%d天", JieQiStr[JQday % 24], day);
    }

    DrawTemperature(gfx, 196, 126, data->temperature);

    GFX_setCursor(gfx, 256, 126);
    GFX_printf(gfx, "%s", mac);
}

void DrawGUI(gui_data_t *data, buffer_callback callback, void *callback_data)
{
    if (data->week_start > 6) data->week_start = 0;

    tm_t tm = {0};
    struct Lunar_Date Lunar;

    transformTime(data->timestamp, &tm);

    Adafruit_GFX gfx;
    int16_t ph = (__HEAP_SIZE - 512) / (data->width / 8);

    if (data->color == 2)
      GFX_begin_3c(&gfx, data->width, data->height, ph);
    else if (data->color == 3)
      GFX_begin_4c(&gfx, data->width, data->height, ph);
    else
      GFX_begin(&gfx, data->width, data->height, ph);

    // 面板物理 128x296（竖屏）；旋转 270° 后逻辑坐标系为 296x128 横屏。
    // 与 2.13 工程保持一致（那边同样用 GFX_ROTATE_270）。
    GFX_setRotation(&gfx, GFX_ROTATE_270);
    gui_data_t ui = *data;
    ui.width  = data->height;   // 296
    ui.height = data->width;    // 128

    GFX_firstPage(&gfx);
    do {
        GFX_fillScreen(&gfx, GFX_WHITE);

        LUNAR_SolarToLunar(&Lunar, tm.tm_year + YEAR0, tm.tm_mon + 1, tm.tm_mday);

        switch (ui.mode) {
            case MODE_CALENDAR:
                DrawCalendar(&gfx, &tm, &Lunar, &ui);
                break;
            case MODE_CLOCK:
                DrawClock(&gfx, &tm, &Lunar, &ui);
                break;
            default:
                break;
        }
        if ((ui.mode == MODE_CALENDAR || ui.mode == MODE_CLOCK) &&
            (tm.tm_year + YEAR0 == 2025 && tm.tm_mon + 1 == 1)) {
            DrawTimeSyncTip(&gfx, &ui);
        }
    } while(GFX_nextPage(&gfx, callback, callback_data));

    GFX_end(&gfx);
}


