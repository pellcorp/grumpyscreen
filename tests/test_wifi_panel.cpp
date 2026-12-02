#include "config.h"
#include "guppyscreen.h"
#include "theme.h"
#include "utils.h"
#include "wifi_panel.h"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <unistd.h>

// Control supplicant replies without a live network or real-time waits, while
// exercising the panel's LVGL timers, retry button and result event handling.
static int starts = 0;
static int scans = 0;
static int commands = 0;
static const std::string normal_results = "bssid / frequency / signal level / flags / ssid\n"
    "00:11:22:33:44:55\t2412\t-42\t[WPA2-PSK-CCMP][ESS]\tHomeNet\n";
static std::string results = normal_results;
static const std::string networks_header = "network id / ssid / bssid / flags\n";
static std::string saved_networks = networks_header;
static std::vector<std::string> command_history;
static std::map<std::string, std::string> interface_ips;

namespace KUtils {
std::vector<std::string> get_interfaces() {
  std::vector<std::string> interfaces;
  for (const auto &entry : interface_ips) {
    interfaces.push_back(entry.first);
  }
  return interfaces;
}
std::string interface_ip(const std::string &interface) {
  const auto found = interface_ips.find(interface);
  return found == interface_ips.end() ? "0.0.0.0" : found->second;
}
std::string get_wifi_interface() { return interface_ips.count("wlan0") ? "wlan0" : ""; }
std::vector<std::string> split(const std::string &text, char delimiter) {
  std::vector<std::string> parts;
  std::istringstream input(text);
  std::string part;
  while (std::getline(input, part, delimiter)) {
    parts.push_back(part);
  }
  return parts;
}
}
WpaEvent::WpaEvent() : hv::EventLoopThread(nullptr) {}
WpaEvent::~WpaEvent() {}
void WpaEvent::start() { ++starts; }
void WpaEvent::scan() { ++scans; }
void WpaEvent::reconnect() {}
void WpaEvent::register_callback(const std::string &, std::function<void(const std::string &)>) {}
std::string WpaEvent::send_command(const std::string &command) {
  ++commands;
  command_history.push_back(command);
  if (command == "SCAN_RESULTS") {
    return results;
  }
  if (command == "LIST_NETWORKS") {
    return saved_networks;
  }
  if (command == "ADD_NETWORK") {
    return "7\n";
  }
  return "OK\n";
}

static lv_obj_t *find_object(lv_obj_t *parent, const lv_obj_class_t *type) {
  if (lv_obj_check_type(parent, type) && !lv_obj_has_flag(parent, LV_OBJ_FLAG_HIDDEN)) {
    return parent;
  }
  for (uint32_t i = 0; i < lv_obj_get_child_cnt(parent); ++i) {
    if (auto *found = find_object(lv_obj_get_child(parent, i), type)) {
      return found;
    }
  }
  return nullptr;
}

static lv_obj_t *find_label(lv_obj_t *parent, const char *text) {
  if (lv_obj_check_type(parent, &lv_label_class) &&
      std::strcmp(lv_label_get_text(parent), text) == 0) {
    return parent;
  }
  for (uint32_t i = 0; i < lv_obj_get_child_cnt(parent); ++i) {
    if (auto *found = find_label(lv_obj_get_child(parent, i), text)) {
      return found;
    }
  }
  return nullptr;
}

static lv_timer_t *scan_timer(WifiPanel &panel) {
  for (auto *timer = lv_timer_get_next(nullptr); timer != nullptr; timer = lv_timer_get_next(timer)) {
    if (timer->timer_cb == WifiPanel::_handle_scan_timeout && timer->user_data == &panel) {
      return timer;
    }
  }
  return nullptr;
}

static void expire_scan(WifiPanel &panel) {
  assert(scan_timer(panel));
  lv_timer_ready(scan_timer(panel));
  lv_timer_handler();
  lv_obj_update_layout(lv_scr_act());
  assert(!scan_timer(panel));
  assert(!find_object(lv_scr_act(), &lv_spinner_class));
}

static void event(WifiPanel &panel, const char *event) {
  panel.handle_wpa_event(event);
  lv_obj_update_layout(lv_scr_act());
}

static void assert_wifi_cleared(lv_obj_t *table) {
  assert(lv_obj_has_flag(table, LV_OBJ_FLAG_HIDDEN));
  assert(lv_table_get_row_cnt(table) == 1);
  for (uint16_t col = 0; col < lv_table_get_col_cnt(table); ++col) {
    assert(std::strcmp(lv_table_get_cell_value(table, 0, col), "") == 0);
  }
}

static void poll_ethernet(WifiPanel &panel) {
  lv_timer_t *poll_timer = nullptr;
  for (auto *timer = lv_timer_get_next(nullptr); timer != nullptr; timer = lv_timer_get_next(timer)) {
    if (timer->timer_cb == WifiPanel::_handle_ethernet_poll_timer && timer->user_data == &panel) {
      poll_timer = timer;
      break;
    }
  }
  assert(poll_timer);
  const int commands_before = commands;
  lv_timer_ready(poll_timer);
  lv_timer_handler();
  lv_obj_update_layout(lv_scr_act());
  assert(commands == commands_before); // Ethernet updates never wait for WPA.
}

static void select_row(lv_obj_t *table, uint16_t row, lv_event_code_t code) {
  // LVGL 8 has no public setter for the active cell.
  auto *data = reinterpret_cast<lv_table_t *>(table);
  data->row_act = row;
  data->col_act = 0;
  lv_event_send(table, LV_EVENT_PRESSED, nullptr);
  lv_event_send(table, code, nullptr);
  lv_obj_update_layout(lv_layer_top());
}

static bool sent(const char *command) {
  return std::find(command_history.begin(), command_history.end(), command) != command_history.end();
}

static void assert_ssid_glyphs(const lv_font_t *font) {
  for (uint32_t letter : {0x0401, 0x0404, 0x0407, 0x0410, 0x042F, 0x0451}) {
    lv_font_glyph_dsc_t glyph;
    assert(lv_font_get_glyph_dsc(font, &glyph, letter, 0) && !glyph.is_placeholder);
    assert(glyph.box_w && glyph.box_h);
    assert(lv_font_get_glyph_bitmap(glyph.resolved_font, letter));
  }
  const uint32_t base_glyphs[] = {'A', '0', 0xF1EB};
  for (uint32_t letter : base_glyphs) {
    lv_font_glyph_dsc_t glyph;
    assert(lv_font_get_glyph_dsc(font, &glyph, letter, 0) && !glyph.is_placeholder);
    assert(glyph.resolved_font == font); // ASCII and icons keep the base font.
  }
}

static void test_ssid_names(std::mutex &lock) {
  for (int size : {12, 16, 18}) {
    assert(Theme::scale_font(size)->fallback == nullptr);
  }
  // Replay the escaped Cyrillic name from #545; scan and saved replies both
  // use WPA's printable representation, even for the currently joined AP.
  const std::string cyrillic = R"(\xd0\xa5\xd0\xbe\xd1\x80\xd0\xb8\xd0\xb7\xd0\xbe\xd0\xbd\xd1\x82)";
  results = normal_results +
      "00:11:22:33:44:66\t2412\t-50\t[WPA2-PSK-CCMP][ESS]\t" + cyrillic + "\n" +
      "00:11:22:33:44:77\t2412\t-60\t[ESS]\tCaf\\xc3\\xa9\n";
  saved_networks = networks_header + "3\t" + cyrillic + "\tany\t[CURRENT]\n";
  interface_ips = {{"wlan0", "192.168.1.40"}};
  {
    WifiPanel panel(lock);
    panel.foreground();
    event(panel, "<3>CTRL-EVENT-SCAN-RESULTS");
    auto *table = find_object(lv_scr_act(), &lv_table_class);
    assert(table && lv_table_get_row_cnt(table) == 3);
    assert(std::strcmp(lv_table_get_cell_value(table, 1, 0), u8"Хоризонт") == 0);
    assert(std::strcmp(lv_table_get_cell_value(table, 2, 0), u8"Café") == 0);
    assert(std::strcmp(lv_table_get_cell_value(table, 1, 1), "192.168.1.40") == 0);
    const auto *font = lv_obj_get_style_text_font(table, LV_PART_ITEMS);
    assert_ssid_glyphs(font);
    for (uint32_t letter : {0x0425, 0x043E, 0x0440, 0x0438, 0x0437, 0x043D, 0x0442}) {
      lv_font_glyph_dsc_t glyph;
      assert(lv_font_get_glyph_dsc(font, &glyph, letter, 0) && !glyph.is_placeholder);
      assert(lv_font_get_glyph_bitmap(glyph.resolved_font, letter));
    }

    // A decoded label must still select/forget the original saved network.
    command_history.clear();
    saved_networks = networks_header + "3\t" + cyrillic + "\tany\t\n";
    select_row(table, 1, LV_EVENT_VALUE_CHANGED);
    assert(sent("SELECT_NETWORK 3"));
    select_row(table, 1, LV_EVENT_LONG_PRESSED);
    auto *confirmation = find_label(lv_layer_top(), u8"Delete Хоризонт?");
    assert(confirmation && lv_obj_is_visible(confirmation));
    assert_ssid_glyphs(lv_obj_get_style_text_font(confirmation, LV_PART_MAIN));
    panel.remove_network(0);
    assert(sent("REMOVE_NETWORK 3"));
    // Remove the confirmation without dispatching its callback again.
    auto *dialog = find_object(lv_layer_top(), &lv_msgbox_class);
    assert(dialog);
    lv_obj_del(lv_obj_get_parent(dialog));
  }
  interface_ips.clear();
  saved_networks = networks_header;

  // Keep display text separate from network identity, including literal
  // escape-looking names and binary names that cannot safely be LVGL text.
  struct Sample { const char *encoded; const char *label; const char *hex; };
  const Sample samples[] = {
    {R"(\xd0\xa5\xd0\xbe\xd1\x80\xd0\xb8\xd0\xb7\xd0\xbe\xd0\xbd\xd1\x82)", u8"Хоризонт", "d0a5d0bed180d0b8d0b7d0bed0bdd182"},
    {R"(Caf\xc3\xa9)", u8"Café", "436166c3a9"},
    {R"(\xe7\xbd\x91\xe7\xbb\x9c)", u8"网络", "e7bd91e7bb9c"},
    {R"(A\"B\\C)", R"(A"B\C)", "4122425c43"},
    {R"(\\xd0\\xa5)", R"(\xd0\xa5)", "5c7864305c786135"},
    {R"(A\x00B)", R"(A\x00B)", "410042"},
    {R"(A\\x00B)", R"(A\x00B)", "415c78303042"},
    {R"(\xff)", R"(\xff)", "ff"},
    {R"(\xc0\xaf)", R"(\xc0\xaf)", "c0af"},
    {R"(\xe0\x80\xaf)", R"(\xe0\x80\xaf)", "e080af"},
    {R"(\xed\xa0\x80)", R"(\xed\xa0\x80)", "eda080"},
    {R"(\xf4\x90\x80\x80)", R"(\xf4\x90\x80\x80)", "f4908080"},
    {R"(A\nB\tC\rD\e)", R"(A\nB\tC\rD\e)", "410a4209430d441b"},
    {"No networks found", "No networks found", "4e6f206e6574776f726b7320666f756e64"},
  };
  results = "bssid / frequency / signal level / flags / ssid\n";
  for (const auto &sample : samples) {
    results += std::string("00:11:22:33:44:55\t2412\t-42\t[ESS]\t") + sample.encoded + "\n";
  }
  {
    WifiPanel panel(lock);
    panel.foreground();
    event(panel, "<3>CTRL-EVENT-SCAN-RESULTS");
    auto *table = find_object(lv_scr_act(), &lv_table_class);
    assert(table && lv_table_get_row_cnt(table) == std::size(samples));
    for (uint16_t row = 0; row < std::size(samples); ++row) {
      const auto &sample = samples[row];
      assert(std::strcmp(lv_table_get_cell_value(table, row, 0), sample.label) == 0);
      select_row(table, row, LV_EVENT_LONG_PRESSED);
      const auto title = std::string("Connect to ") + sample.label;
      auto *label = find_label(lv_layer_top(), title.c_str());
      assert(label && lv_obj_is_visible(label));
      if (row == 0) {
        assert_ssid_glyphs(lv_obj_get_style_text_font(label, LV_PART_MAIN));
        auto *password = find_object(lv_layer_top(), &lv_textarea_class);
        assert(password && lv_obj_get_style_text_font(password, LV_PART_MAIN) == Theme::scale_font(18));
      }
      command_history.clear();
      assert(panel.connect("password"));
      assert(sent((std::string("SET_NETWORK 7 ssid ") + sample.hex).c_str()));
      panel.show_connecting_status(sample.encoded);
      assert(std::strcmp(lv_table_get_cell_value(table, row, 1), "") == 0);
      panel.set_network_status(sample.encoded, "Selected", LV_SYMBOL_WIFI);
      assert(std::strcmp(lv_table_get_cell_value(table, row, 1), "Selected") == 0);
      panel.cancel_password_dialog();
      assert(sent("REMOVE_NETWORK 7"));
    }
  }
  results = normal_results;
}

static void test_ethernet_without_wifi(std::mutex &lock) {
  interface_ips = {{"eth0", "192.168.1.10"}};
  const int commands_before = commands;
  WifiPanel panel(lock);
  panel.foreground();
  panel.start_network();
  lv_obj_update_layout(lv_scr_act());
  auto *ethernet = find_object(lv_scr_act(), &lv_table_class);
  assert(ethernet && lv_obj_is_visible(ethernet));
  assert(std::strcmp(lv_table_get_cell_value(ethernet, 0, 0), "Ethernet") == 0);
  assert(std::strcmp(lv_table_get_cell_value(ethernet, 0, 1), "192.168.1.10") == 0);
  assert(!lv_obj_has_flag(ethernet, LV_OBJ_FLAG_CLICKABLE));
  assert(commands == commands_before); // Visible before any supplicant response.

  expire_scan(panel);
  auto *error = find_label(lv_scr_act(), "Wi-Fi scan timed out. Please try again.");
  assert(error && lv_obj_is_visible(error) && lv_obj_is_visible(ethernet));
  lv_area_t ethernet_bounds, error_bounds;
  lv_obj_get_coords(ethernet, &ethernet_bounds);
  lv_obj_get_coords(lv_obj_get_parent(error), &error_bounds);
  assert(ethernet_bounds.y2 < error_bounds.y1);
  assert(error_bounds.y2 < lv_disp_get_ver_res(nullptr));

  auto *retry = find_label(lv_scr_act(), "Retry");
  assert(retry && lv_obj_is_visible(retry));
  lv_event_send(lv_obj_get_parent(retry), LV_EVENT_CLICKED, nullptr);
  results = normal_results;
  event(panel, "<3>CTRL-EVENT-SCAN-RESULTS");
  assert(lv_obj_is_visible(ethernet) && !lv_obj_is_visible(error));
  auto *network_panel = lv_obj_get_parent(ethernet);
  auto *wifi = lv_obj_get_child(network_panel, -1);
  assert(lv_obj_check_type(wifi, &lv_table_class) && lv_obj_is_visible(wifi));
  assert(std::strcmp(lv_table_get_cell_value(wifi, 0, 0), "HomeNet") == 0);
  assert(lv_table_get_row_cnt(wifi) == 1);

  panel.foreground();
  assert_wifi_cleared(wifi);
  assert(lv_obj_is_visible(ethernet));
  event(panel, "<3>CTRL-EVENT-SCAN-FAILED ret=-1");
  error = find_label(lv_scr_act(), "Wi-Fi scan failed. Please try again.");
  assert(error && lv_obj_is_visible(error) && lv_obj_is_visible(ethernet));
  assert_wifi_cleared(wifi);
  panel.foreground();
  results.clear();
  event(panel, "<3>CTRL-EVENT-SCAN-RESULTS");
  error = find_label(lv_scr_act(), "Could not read Wi-Fi scan results. Please try again.");
  assert(error && lv_obj_is_visible(error) && lv_obj_is_visible(ethernet));
  assert_wifi_cleared(wifi);

  interface_ips["eth0"] = "0.0.0.0";
  poll_ethernet(panel);
  assert(std::strcmp(lv_table_get_cell_value(ethernet, 0, 1), "Not connected") == 0);
  interface_ips["eth0"] = "192.168.1.20";
  poll_ethernet(panel);
  assert(std::strcmp(lv_table_get_cell_value(ethernet, 0, 1), "192.168.1.20") == 0);
  interface_ips.clear();
  poll_ethernet(panel);
  assert(!lv_obj_is_visible(ethernet));
  assert_wifi_cleared(wifi);
  interface_ips["enp3s0"] = "192.168.1.30";
  poll_ethernet(panel);
  assert(lv_obj_is_visible(ethernet));
  assert(std::strcmp(lv_table_get_cell_value(ethernet, 0, 1), "192.168.1.30") == 0);
  interface_ips.clear();
}

int main() {
  assert(Config::get_instance()->load("grumpyscreen.cfg"));
  lv_init();
  static lv_color_t pixels[800];
  lv_disp_draw_buf_t buffer;
  lv_disp_draw_buf_init(&buffer, pixels, nullptr, 800);
  lv_disp_drv_t driver;
  lv_disp_drv_init(&driver);
#ifdef GUPPY_SMALL_SCREEN
  const bool small = true;
#else
  const bool small = false;
#endif
  driver.hor_res = small ? 480 : 800;
  driver.ver_res = small ? 272 : 480;
  driver.dpi = LV_DPI_DEF * driver.hor_res / 480;
  driver.draw_buf = &buffer;
  driver.flush_cb = [](lv_disp_drv_t *driver, const lv_area_t *, lv_color_t *) {
    lv_disp_flush_ready(driver);
  };
  auto *display = lv_disp_drv_register(&driver);
  auto *theme = lv_theme_default_init(display, Theme::cfg_col("primary_colour"),
      Theme::cfg_col("secondary_colour"), true, Theme::scale_font(12));
  static lv_theme_t custom_theme = *theme;
  lv_theme_set_parent(&custom_theme, theme);
  lv_theme_set_apply_cb(&custom_theme, GuppyScreen::new_theme_apply_cb);
  lv_disp_set_theme(display, &custom_theme);
  std::mutex lock;

  {
    WifiPanel panel(lock);
    panel.foreground();
    auto *timer = scan_timer(panel);
    assert(timer);
    assert(find_object(lv_scr_act(), &lv_spinner_class));
    panel.foreground();
    assert(scan_timer(panel) == timer); // Reopening must not postpone the deadline.
    assert(commands == 0);
    panel.start_network();
    assert(starts == 1);

    // Supplicant never attaches or never emits a completion event.
    expire_scan(panel);
    auto *error = find_label(lv_scr_act(), "Wi-Fi scan timed out. Please try again.");
    assert(error && lv_obj_is_visible(error));
    auto *retry = find_label(lv_scr_act(), "Retry");
    assert(retry && lv_obj_is_visible(retry));
    lv_obj_update_layout(lv_scr_act());
    assert(lv_obj_get_scroll_bottom(lv_obj_get_parent(error)) == 0);
    lv_event_send(lv_obj_get_parent(retry), LV_EVENT_CLICKED, nullptr);
    assert(scans == 1 && commands == 0); // Refresh queues work instead of blocking the UI.
    assert(scan_timer(panel) && !lv_obj_is_visible(error));

    results = normal_results + "00:11:22:33:44:66\t5180\t-55\t[WPA2-PSK-CCMP][ESS]\tWorkshop_5G\n";
    event(panel, "<3>CTRL-EVENT-SCAN-RESULTS");
    auto *table = find_object(lv_scr_act(), &lv_table_class);
    assert(table && lv_obj_is_visible(table));
    assert(std::strcmp(lv_table_get_cell_value(table, 0, 0), "HomeNet") == 0);
    assert(lv_table_get_row_cnt(table) == 2);
    assert(!scan_timer(panel) && !find_object(lv_scr_act(), &lv_spinner_class));
    assert(!lv_obj_is_visible(error));

    panel.foreground();
    assert_wifi_cleared(table); // Old entries disappear as soon as a scan starts.
    expire_scan(panel);
    assert(lv_obj_is_visible(error));
    assert_wifi_cleared(table); // A failed refresh must not restore stale results.
    event(panel, "<3>CTRL-EVENT-SCAN-RESULTS");
    assert(!lv_obj_is_visible(error)); // A delayed successful scan can recover.
    assert(lv_obj_is_visible(table) && lv_table_get_row_cnt(table) == 2);

    panel.foreground();
    assert_wifi_cleared(table);
    event(panel, "<3>CTRL-EVENT-SCAN-FAILED ret=-1");
    error = find_label(lv_scr_act(), "Wi-Fi scan failed. Please try again.");
    assert(error && lv_obj_is_visible(error) && !scan_timer(panel));
    assert_wifi_cleared(table);

    for (const auto &invalid : {"", "FAIL\n"}) {
      results = invalid;
      panel.foreground();
      event(panel, "<3>CTRL-EVENT-SCAN-RESULTS");
      error = find_label(lv_scr_act(), "Could not read Wi-Fi scan results. Please try again.");
      assert(error && lv_obj_is_visible(error) && !scan_timer(panel));
      assert_wifi_cleared(table);
    }
    results = "bssid / frequency / signal level / flags / ssid\n";
    panel.foreground();
    event(panel, "<3>CTRL-EVENT-SCAN-RESULTS");
    assert(!scan_timer(panel) && !lv_obj_is_visible(error));
    assert(lv_obj_is_visible(table));
    assert(std::strcmp(lv_table_get_cell_value(table, 0, 0), "No networks found") == 0);
    panel.foreground(); // Destruction must remove a pending timeout and spinner.
  }
  test_ethernet_without_wifi(lock);
  test_ssid_names(lock);
  assert(!find_object(lv_scr_act(), &lv_spinner_class));
  for (auto *timer = lv_timer_get_next(nullptr); timer != nullptr; timer = lv_timer_get_next(timer)) {
    assert(timer->timer_cb != WifiPanel::_handle_scan_timeout);
    assert(timer->timer_cb != WifiPanel::_handle_ethernet_poll_timer);
  }

  const auto config_path = "/tmp/grumpyscreen-wifi-test-" + std::to_string(getpid()) + ".cfg";
  for (const auto &value : {"", "0", "-1", "invalid", "1", "2", "30", "4294967", "4294968", "9223372036854775807"}) {
    std::ofstream(config_path) << "[ui]\nwifi_scan_timeout_sec: " << value << '\n';
    assert(Config::get_instance()->load("grumpyscreen.cfg"));
    assert(Config::get_instance()->load_override(config_path));
    WifiPanel panel(lock);
    panel.foreground();
    const uint32_t expected = std::strcmp(value, "1") == 0 ? 1000
        : std::strcmp(value, "2") == 0 ? 2000
        : std::strcmp(value, "30") == 0 ? 30000
        : std::strcmp(value, "4294967") == 0 ? 4294967000U : 15000;
    assert(scan_timer(panel) && scan_timer(panel)->period == expected);
  }
  std::ofstream(config_path) << "[ui]\n"; // Older configs do not have the setting.
  assert(Config::get_instance()->load(config_path));
  {
    WifiPanel panel(lock);
    panel.foreground();
    assert(scan_timer(panel) && scan_timer(panel)->period == 15000);
  }
  std::remove(config_path.c_str());
  std::puts("wifi panel tests passed");
}
