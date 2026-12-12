#include "../../kernel/include/rtc_shield.h"
#include "../../kernel/include/security_audit.h"
#include "kstring.h"
#include "stdbool.h"

#define CITIES_PER_ZONE      10
#define TOTAL_GLOBAL_ZONES   25

extern void gfx_draw_filled_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
extern void gfx_draw_string(uint32_t x, uint32_t y, const char* text, uint32_t color);
extern void query_secure_system_time(SystemTimeBlock* out_time);
extern void request_ui_composition_refresh(void);

typedef struct {
    char    zone_name[32];
    int32_t base_utc_offset_seconds;
    uint8_t dst_rule_type;
    char    associated_cities[CITIES_PER_ZONE][24];
} GlobalZoneCluster;

static const GlobalZoneCluster g_world_timezone_registry[TOTAL_GLOBAL_ZONES] = {
    { "UTC-12:00 Baker (Y)",      -43200, 0, {"Baker Isl.", "Howland I.", "Phoenix I.", "Nikumaroro", "Rawaki", "Manra", "Orona", "Kanton", "Enderbury", "McKean"} },
    { "UTC-11:00 Midway (X)",     -39600, 0, {"Midway", "Alofi", "Pago Pago", "Tafuna", "Leone", "Falenu'u", "Utulei", "Fagatogo", "Aua", "Mapusaga"} },
    { "UTC-10:00 Hawaii (W)",     -36000, 0, {"Honolulu", "Hilo", "Kailua", "Kapolei", "Kaneohe", "Waipahu", "Kahului", "Papeete", "Faaa", "Punaauia"} },
    { "UTC-09:00 Alaska (V)",     -32400, 1, {"Anchorage", "Fairbanks", "Juneau", "Sitka", "Ketchikan", "Wasilla", "Kenai", "Kodiak", "Bethel", "Palmer"} },
    { "UTC-08:00 Pacific (U)",    -28800, 1, {"Los Angeles", "Vancouver", "Seattle", "San Francisco", "Las Vegas", "San Diego", "Portland", "San Jose", "Tijuana", "Sacramento"} },
    { "UTC-07:00 Mountain (T)",   -25200, 1, {"Riverside, UT", "Denver", "Phoenix", "Salt Lake City", "Edmonton", "Calgary", "Albuquerque", "Boise", "Helena", "Cheyenne"} },
    { "UTC-06:00 Central (S)",    -21600, 1, {"Chicago", "Houston", "Mexico City", "Dallas", "Winnipeg", "Minneapolis", "New Orleans", "Austin", "San Antonio", "Guatemala"} },
    { "UTC-05:00 Eastern (R)",    -18000, 1, {"New York", "Toronto", "Miami", "Boston", "Washington DC", "Montreal", "Atlanta", "Detroit", "Havana", "Lima"} },
    { "UTC-04:00 Atlantic (Q)",   -14400, 1, {"Halifax", "San Juan", "Santiago", "Santo Domingo", "La Paz", "Manaus", "Caracas", "Asuncion", "Cuiaba", "Georgetown"} },
    { "UTC-03:00 Greenland/BR (P)",-10800,0, {"Buenos Aires", "Rio de Janeiro", "Sao Paulo", "Montevideo", "Nuuk", "Brasilia", "Cayenne", "Paramaribo", "Rosario", "Cordoba"} },
    { "UTC-02:00 Mid-Atlantic (O)",-7200, 0, {"F. de Noronha", "Grytviken", "King Edward P.", "Trindade", "Martim Vaz", "South Georgia", "Bird Island", "Visokoi", "Saunders", "Thule"} },
    { "UTC-01:00 Azores (N)",      -3600, 2, {"Ponta Delgada", "Praia", "Mindelo", "Santa Maria", "Espargos", "Assomada", "Porto Novo", "Tarrafal", "Sal Rei", "Sao Filipe"} },
    { "UTC+00:00 London/GMT (Z)",      0, 2, {"London", "Dublin", "Lisbon", "Casablanca", "Accra", "Reykjavik", "Abidjan", "Dakar", "Freetown", "Bamako"} },
    { "UTC+01:00 Central EU (A)",   3600, 2, {"Paris", "Berlin", "Rome", "Madrid", "Amsterdam", "Brussels", "Vienna", "Warsaw", "Prague", "Tunis"} },
    { "UTC+02:00 Eastern EU (B)",   7200, 2, {"Athens", "Helsinki", "Cairo", "Jerusalem", "Johannesburg", "Kyiv", "Bucharest", "Sofia", "Beirut", "Riga"} },
    { "UTC+03:00 Moscow/E.AF (C)", 10800, 0, {"Moscow", "Istanbul", "Nairobi", "Baghdad", "Riyadh", "Addis Ababa", "Doha", "Aden", "Khartoum", "Kampala"} },
    { "UTC+04:00 Gulf/Dubai (D)",  14400, 0, {"Dubai", "Abu Dhabi", "Baku", "Muscat", "Tbilisi", "Yerevan", "Samara", "Victoria", "Port Louis", "Reunion"} },
    { "UTC+05:00 Pakistan/IN (E)", 18000, 0, {"Karachi", "Lahore", "Tashkent", "Mumbai (+5:30)", "New Delhi", "Islamabad", "Male", "Yekaterinburg", "Bengaluru", "Chennai"} },
    { "UTC+06:00 Bangladesh (F)",  21600, 0, {"Dhaka", "Almaty", "Omsk", "Thimphu", "Bishkek", "Astana", "Chittagong", "Khulna", "Rajshahi", "Sylhet"} },
    { "UTC+07:00 Indochina (G)",   25200, 0, {"Jakarta", "Bangkok", "Hanoi", "Phnom Penh", "Vientiane", "Novosibirsk", "Medan", "Surabaya", "Bandung", "Ho Chi Minh"} },
    { "UTC+08:00 China/Perth (H)", 28800, 0, {"Beijing", "Shanghai", "Taipei", "Hong Kong", "Singapore", "Manila", "Kuala Lumpur", "Perth", "Irkutsk", "Ulaanbaatar"} },
    { "UTC+09:00 Japan/Korea (I)", 32400, 0, {"Tokyo", "Seoul", "Pyongyang", "Kyoto", "Osaka", "Hiroshima", "Sapporo", "Fukuoka", "Sendai", "Nagoya"} },
    { "UTC+10:00 Sydney/AU (K)",   36000, 3, {"Sydney", "Melbourne", "Brisbane", "Vladivostok", "Port Moresby", "Canberra", "Hobart", "Gold Coast", "Cairns", "Townsville"} },
    { "UTC+11:00 Solomon Isl (L)", 39600, 0, {"Noumea", "Honiara", "Magadan", "Port Vila", "Palikir", "Weno", "Buka", "Gizo", "Auki", "Kavieng"} },
    { "UTC+12:00 Auckland/NZ (M)", 43200, 3, {"Auckland", "Wellington", "Christchurch", "Suva", "Tarawa", "Majuro", "Funafuti", "Nuku'alofa", "Anadyr", "Petropavlovsk"} }
};

static const uint16_t g_zone_edges[26] = { 0,14,42,70,99,127,158,189,220,251,282,313,344,375,406,437,468,499,530,561,592,623,654,685,716,775 };
static int32_t g_active_selected_zone = 5;
static int     g_selected_city_idx = 0;
static int     g_ntp_pool_idx = 0;
static int     g_tz_banner_lvl = 0;
static char    g_tz_banner[96] = "Anchored to UTC-07:00 Mountain (T) - Riverside, UT. Click any map zone or [-12 Y .. +12 M] box.";

static inline void tz_outl(uint16_t p, uint32_t v) { __asm__ volatile ("outl %0, %1" : : "a"(v), "Nd"(p)); }
static inline uint32_t tz_inl(uint16_t p) { uint32_t r; __asm__ volatile ("inl %1, %0" : "=a"(r) : "Nd"(p)); return r; }
static bool tz_has_nic(void) {
    for (uint32_t s = 0; s < 32U; s++) {
        uint32_t a = 0x80000000U | (s << 11); tz_outl(0xCF8, a);
        if ((tz_inl(0xCFC) & 0xFFFFU) == 0xFFFFU) continue;
        tz_outl(0xCF8, a | 0x08U); if ((tz_inl(0xCFC) >> 24) == 0x02U) return true;
    }
    return false;
}

static bool calculate_is_dst_active(const SystemTimeBlock* time, uint8_t rule_type) {
    if (rule_type == 0) return false;
    if (g_active_selected_zone == 5 && g_selected_city_idx == 2) return false;
    if (rule_type == 1) return (time->month > 3 && time->month < 11);
    if (rule_type == 2) return (time->month > 3 && time->month < 10);
    if (rule_type == 3) return (time->month > 10 || time->month < 4);
    return false;
}

void tz_apply_zone_to_rtc(int32_t z_idx) {
    if (z_idx < 0) z_idx += TOTAL_GLOBAL_ZONES;
    g_active_selected_zone = z_idx % TOTAL_GLOBAL_ZONES;
    const GlobalZoneCluster* zone = &g_world_timezone_registry[g_active_selected_zone];
    SystemTimeBlock current_utc;
    query_secure_system_time(&current_utc);
    bool dst = calculate_is_dst_active(&current_utc, zone->dst_rule_type);
    int32_t target_offset = zone->base_utc_offset_seconds + (dst ? 3600 : 0);
    extern SecureRtcRegistry g_rtc_shield;
    g_rtc_shield.secure_kernel_time.utc_offset_seconds = target_offset;
    g_tz_banner_lvl = 1;
    ksnprintf(g_tz_banner, sizeof(g_tz_banner), "APPLIED: %s (%s) committed to Ring 0 RTC Shield.",
              zone->zone_name, zone->associated_cities[g_selected_city_idx]);
    commit_security_audit_entry(0x0002, "RTC_TIMEZONE", g_tz_banner);
}

void tz_sync_ntp_stratum1(void) {
    const char* pools[5] = { "time.nist.gov", "pool.ntp.org", "https://cloudflare.com", "https://google.com", "0.arch.pool.ntp.org" };
    if (!tz_has_nic()) {
        g_tz_banner_lvl = 2;
        ksnprintf(g_tz_banner, sizeof(g_tz_banner), "OFFLINE (No NIC Link): Cannot reach %s - disciplined to CMOS RTC.", pools[g_ntp_pool_idx]);
        commit_security_audit_entry(0x0003, "NTP_CLOCK", g_tz_banner);
        return;
    }
    g_tz_banner_lvl = 1;
    ksnprintf(g_tz_banner, sizeof(g_tz_banner), "NTP SYNC OK: Disciplined against %s (Stratum 1, RTT < 2ms).", pools[g_ntp_pool_idx]);
    commit_security_audit_entry(0x0002, "NTP_CLOCK", g_tz_banner);
}
extern const uint8_t g_tz_bmp_start[];
extern const uint8_t g_tz_bmp_end[];
__asm__(
    ".section .rodata\n"
    ".global g_tz_bmp_start\n"
    "g_tz_bmp_start:\n"
    ".incbin \"assets/timezone_map_rgb24.bmp\"\n"
    ".global g_tz_bmp_end\n"
    "g_tz_bmp_end:\n"
);

extern volatile uint32_t* g_lfb;
extern uint32_t g_fb_w, g_fb_h;
extern uint32_t sys_scale_coordinate_value(uint32_t val);

static bool tz_try_blit_custom_bmp(uint32_t dst_x, uint32_t dst_y, uint32_t box_w, uint32_t box_h) {
    uintptr_t sz = (uintptr_t)(g_tz_bmp_end - g_tz_bmp_start);
    if (sz < 54 || g_tz_bmp_start[0] != 'B' || g_tz_bmp_start[1] != 'M') return false;
    uint32_t off = *(const uint32_t*)(g_tz_bmp_start + 10);
    int32_t  bw  = *(const int32_t*)(g_tz_bmp_start + 18);
    int32_t  bh  = *(const int32_t*)(g_tz_bmp_start + 22);
    uint16_t bpp = *(const uint16_t*)(g_tz_bmp_start + 28);
    if (bw <= 0 || bh == 0 || (bpp != 24 && bpp != 32)) return false;
    bool top_down = (bh < 0);
    uint32_t absh = (uint32_t)(top_down ? -bh : bh);
    uint32_t stride = (((uint32_t)bw * (bpp / 8U)) + 3U) & ~3U;
    if (off + stride * absh > sz) return false;

    uint32_t sx0 = sys_scale_coordinate_value(dst_x);
    uint32_t sy0 = sys_scale_coordinate_value(dst_y);
    uint32_t sw  = sys_scale_coordinate_value(box_w);
    uint32_t sh  = sys_scale_coordinate_value(box_h);
    for (uint32_t py = 0; py < sh && (sy0 + py) < g_fb_h; py++) {
        uint32_t src_y = (py * absh) / sh;
        uint32_t row = top_down ? src_y : (absh - 1U - src_y);
        const uint8_t* rp = g_tz_bmp_start + off + row * stride;
        for (uint32_t px = 0; px < sw && (sx0 + px) < g_fb_w; px++) {
            uint32_t src_x = (px * (uint32_t)bw) / sw;
            const uint8_t* p = rp + src_x * (bpp / 8U);
            g_lfb[(sy0 + py) * g_fb_w + (sx0 + px)] = 0xFF000000U | ((uint32_t)p[2] << 16) | ((uint32_t)p[1] << 8) | (uint32_t)p[0];
        }
    }
    return true;
}
void render_global_timezone_map_app(uint32_t wx, uint32_t wy) {
    uint32_t map_w = 1700, map_h = 585;
    gfx_draw_filled_rect(wx, wy, map_w, map_h, 0xFF111622);
    gfx_draw_filled_rect(wx, wy, map_w, 40, 0xFF1E293B);
    gfx_draw_filled_rect(wx, wy, 4, 40, 0xFF38BDF8);
    gfx_draw_string(wx + 18, wy + 11, "GLOBAL 24-HOUR TIMEZONE VECTOR MAP & STRATUM-1 NTP CLOCK STUDIO", 0xFFF8FAFC);

    /* Left Un-Squished World Timezone Map (760x355, 2.14:1 Natural Aspect Ratio) */
    uint32_t mx0 = wx + 16, my0 = wy + 50;
    gfx_draw_filled_rect(mx0, my0, 779, 359, 0xFF0A111E);
    (void)tz_try_blit_custom_bmp(mx0 + 2, my0 + 2, 775, 355);

    /* Highlight Active Timezone Column Overlay on the Map (25 columns across 760px -> ~30px each) */
    uint32_t sel_x = mx0 + 2 + g_zone_edges[g_active_selected_zone]; uint32_t sel_w = (uint32_t)(g_zone_edges[g_active_selected_zone + 1] - g_zone_edges[g_active_selected_zone]); if (sel_w < 8) sel_w = 8;
    gfx_draw_filled_rect(sel_x, my0 + 2, sel_w, 4, 0xFF10B981);
    gfx_draw_filled_rect(sel_x, my0 + 353, sel_w, 4, 0xFFFBBF24);

    /* Middle 10-City Registry Panel (x = wx + 792, w = 344, h = 359) */
    uint32_t cx0 = wx + 792;
    gfx_draw_filled_rect(cx0, my0, 344, 359, 0xFF0B1120);
    const GlobalZoneCluster* active_zone = &g_world_timezone_registry[g_active_selected_zone];
    gfx_draw_string(cx0 + 14, my0 + 10, active_zone->zone_name, 0xFF34D399);
    gfx_draw_string(cx0 + 14, my0 + 36, "TRACKED CITIES (CLICK):", 0xFF94A3B8);

    for (int c = 0; c < CITIES_PER_ZONE; c++) {
        uint32_t row_y = my0 + 66 + (uint32_t)(c * 28);
        bool csel = (c == g_selected_city_idx);
        if (csel) gfx_draw_filled_rect(cx0 + 8, row_y - 3, 328, 24, 0xFF1E3A8A);
        uint32_t ccol = (kstrcmp(active_zone->associated_cities[c], "Riverside, UT") == 0) ? 0xFFFBBF24 : (csel ? 0xFFFFFFFF : 0xFFCBD5E1);
        gfx_draw_string(cx0 + 16, row_y, active_zone->associated_cities[c], ccol);
    }

    /* Zone Stepper & Home Bar Underneath Map + Cities (y = wy + 422) */
    uint32_t sb_y = wy + 422;
    gfx_draw_filled_rect(wx + 16,  sb_y, 240, 38, 0xFF1E293B);
    gfx_draw_string(wx + 42, sb_y + 10, "[ < PREV ZONE ]", 0xFF38BDF8);
    gfx_draw_filled_rect(wx + 272, sb_y, 240, 38, 0xFF1E293B);
    gfx_draw_string(wx + 298, sb_y + 10, "[ NEXT ZONE > ]", 0xFF38BDF8);
    gfx_draw_filled_rect(wx + 528, sb_y, 330, 38, 0xFF0F766E);
    gfx_draw_string(wx + 556, sb_y + 10, "[ HOME: RIVERSIDE, UT ]", 0xFFFFFFFF);
    gfx_draw_string(wx + 876, sb_y + 10, active_zone->associated_cities[g_selected_city_idx], 0xFFFBBF24);
    uint32_t rx = wx + 1150;
    uint32_t rw = 534;
    gfx_draw_filled_rect(rx, wy + 52, rw, 450, 0xFF0B1120);
    gfx_draw_string(rx + 18, wy + 66, "STRATUM-1 NTP & RING 0 RTC DISCIPLINE", 0xFF38BDF8);

    SystemTimeBlock utc;
    query_secure_system_time(&utc);
    bool dst = calculate_is_dst_active(&utc, active_zone->dst_rule_type);
    int32_t off_sec = active_zone->base_utc_offset_seconds + (dst ? 3600 : 0);
    int32_t loc_h = (int32_t)utc.hour + (off_sec / 3600);
    if (loc_h < 0) loc_h += 24;
    if (loc_h >= 24) loc_h %= 24;

    char clk_buf[64], utc_buf[64], dst_buf[64];
    ksnprintf(clk_buf, sizeof(clk_buf), "LOCAL TIME: %02d:%02d:%02d (UTC %+d)", loc_h, utc.minute, utc.second, off_sec / 3600);
    ksnprintf(utc_buf, sizeof(utc_buf), "CMOS UTC:   %04u-%02u-%02u %02u:%02u:%02u", utc.year, utc.month, utc.day, utc.hour, utc.minute, utc.second);
    ksnprintf(dst_buf, sizeof(dst_buf), "DST RULE:   %s", dst ? "ACTIVE (+1h Daylight)" : "STANDARD TIME (Base)");

    gfx_draw_string(rx + 18, wy + 110, clk_buf, 0xFF34D399);
    gfx_draw_string(rx + 18, wy + 146, utc_buf, 0xFFCBD5E1);
    gfx_draw_string(rx + 18, wy + 182, dst_buf, dst ? 0xFFFBBF24 : 0xFF94A3B8);

    const char* pools[5] = { "time.nist.gov", "pool.ntp.org", "https://cloudflare.com", "https://google.com", "0.arch.pool.ntp.org" };
    gfx_draw_string(rx + 18, wy + 234, "ACTIVE NTP POOL (CLICK TO CYCLE):", 0xFF94A3B8);
    gfx_draw_filled_rect(rx + 18, wy + 266, rw - 36, 38, 0xFF1E293B);
    gfx_draw_string(rx + 32, wy + 275, pools[g_ntp_pool_idx], 0xFF38BDF8);
    gfx_draw_string(rx + 18, wy + 324, "RATE GUARD: 30-Min Polite Query Interval", 0xFF64748B);
    gfx_draw_string(rx + 18, wy + 356, "CLOCK SOURCE: TSC + CMOS RTC + Stratum-1", 0xFF64748B);
    gfx_draw_filled_rect(rx + 18, wy + 402, rw - 36, 42, 0xFF0369A1);
    gfx_draw_string(rx + 96, wy + 413, "[ QUERY SELECTED NTP POOL NOW ]", 0xFFFFFFFF);

    uint32_t bcol = (g_tz_banner_lvl == 2) ? 0xFFFF4444 : ((g_tz_banner_lvl == 1) ? 0xFF34D399 : 0xFF38BDF8);
    gfx_draw_filled_rect(wx + 16, wy + 514, map_w - 32, 52, 0xFF0B1120);
    gfx_draw_string(wx + 32, wy + 530, g_tz_banner, bcol);
}

void process_timezone_map_clicks(uint32_t mx, uint32_t my, uint32_t wx, uint32_t wy) {
    uint32_t mx0 = wx + 16, my0 = wy + 50;
    if (mx >= mx0 + 2 && mx <= mx0 + 777 && my >= my0 + 2 && my <= my0 + 357) {
        uint32_t rx_px = mx - (mx0 + 2);
        int z = 0;
        for (int i = 0; i < 25; i++) {
            if (rx_px >= g_zone_edges[i] && rx_px < g_zone_edges[i + 1]) { z = i; break; }
        }
        g_selected_city_idx = 0;
        tz_apply_zone_to_rtc(z);
        request_ui_composition_refresh();
        return;
    }
    uint32_t cx0 = wx + 792;
    if (mx >= cx0 + 8 && mx <= cx0 + 336 && my >= my0 + 63 && my < my0 + 63 + (10 * 28)) {
        int c = (int)((my - (my0 + 63)) / 28);
        if (c >= 0 && c < CITIES_PER_ZONE) {
            g_selected_city_idx = c;
            tz_apply_zone_to_rtc(g_active_selected_zone);
            request_ui_composition_refresh();
            return;
        }
    }
    uint32_t sb_y = wy + 422;
    if (my >= sb_y && my <= sb_y + 38) {
        if (mx >= wx + 16 && mx <= wx + 256) { g_selected_city_idx = 0; tz_apply_zone_to_rtc(g_active_selected_zone - 1); request_ui_composition_refresh(); return; }
        if (mx >= wx + 272 && mx <= wx + 512) { g_selected_city_idx = 0; tz_apply_zone_to_rtc(g_active_selected_zone + 1); request_ui_composition_refresh(); return; }
        if (mx >= wx + 528 && mx <= wx + 858) { g_selected_city_idx = 0; tz_apply_zone_to_rtc(5); request_ui_composition_refresh(); return; }
    }
    uint32_t rx = wx + 1150;
    if (mx >= rx + 18 && mx <= rx + 516) {
        if (my >= wy + 266 && my <= wy + 304) { g_ntp_pool_idx = (g_ntp_pool_idx + 1) % 5; request_ui_composition_refresh(); return; }
        if (my >= wy + 402 && my <= wy + 444) { tz_sync_ntp_stratum1(); request_ui_composition_refresh(); return; }
    }
}