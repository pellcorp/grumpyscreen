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
std::string get_wifi_interface() { return ""; }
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
  if (command == "SCAN_RESULTS") {
    return results;
  }
  if (command == "LIST_NETWORKS") {
    return "network id / ssid / bssid / flags\n";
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

int main(int argc, char **argv) {
  assert(Config::get_instance()->load("grumpyscreen.cfg"));
  lv_init();
  static lv_color_t pixels[800];
  lv_disp_draw_buf_t buffer;
  lv_disp_draw_buf_init(&buffer, pixels, nullptr, 800);
  lv_disp_drv_t driver;
  lv_disp_drv_init(&driver);
  const bool small = argc > 1 && std::strcmp(argv[1], "--small") == 0;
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
