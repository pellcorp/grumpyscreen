#ifndef __HH_BACKEND_H__
#define __HH_BACKEND_H__

#include "mmu_backend.h"
#include "websocket_client.h"

#include <chrono>
#include <map>

// Happy Hare driver: reads the single "mmu" printer object, speaks MMU_*.
class HhBackend : public MmuBackend {
 public:
  HhBackend(KWebSocketClient &ws) : ws(ws) {}

  const char *vendor() const override { return "Happy Hare"; }
  const char *backup_label() const override { return "Endless\nSpool"; }

  bool detect() override;
  bool owns_update(json &j) override;
  void refresh() override;

  void load(int slot) override;
  void unload() override;
  void eject(int slot) override;
  void set_colour(int slot, const std::string &hex) override;
  void set_material(int slot, const std::string &material) override;
  void set_backup(int slot, int backup) override;
  void reset_failure() override;
  bool can_set_bypass() const override;
  void set_bypass(bool enabled) override;

  // Happy Hare refuses filament motion mid-print (its own toolchanges drive it
  // then) and while it is paused waiting to be recovered.
  bool can_load(int slot) const override;
  bool can_unload() const override;
  bool can_eject(int slot) const override;
  bool can_set_backup(int slot) const override;
  // can_clear_colour() is left at true: MMU_GATE_MAP's validate_color accepts
  // an empty string and stores it, so "no colour" is a colour Happy Hare has.

  // MMU_TTG_MAP: any tool in ttg_map, several tools to a gate allowed
  bool can_map_tool(int tool) const override;
  void map_tool(int tool, int slot) override;
  bool can_share_slot() const override { return true; }

  // pull mode too, through MMU_SPOOLMAN
  bool can_assign_spool() const override { return enabled && spoolman; }
  void assign_spool(int slot, int spool_id) override;
  const char *assign_spool_refusal() const override {
    return enabled ? "is not linked to Spoolman" : "is disabled";
  }

 private:
  void fetch_spoolman_weights();
  void gate_map(int slot, const std::string &args);
  void send_groups(const std::vector<int> &groups);
  std::vector<int> current_groups() const;
  // busy() already covers the paused states: they report Error
  bool motion_ok() const { return enabled && !busy() && !in_print; }

  KWebSocketClient &ws;

  // HH publishes gate_spool_id but never grams; weights come from spoolman
  struct SpoolWeight {
    int remaining = 0;
    int full = 0;
  };
  std::map<int, SpoolWeight> spool_weights;  // by spool id
  std::vector<int> fetched_spool_ids;    // ids covered by the last fetch
  std::chrono::steady_clock::time_point last_fetch;
  bool fetch_failed = false;             // last fetch got nothing back

  bool enabled = true;          // MMU ENABLE=0 refuses every command
  bool spoolman_pull = false;   // spoolman owns the gate map
  int num_tools = 0;            // ttg_map length
  bool filament_loaded = false; // in the extruder, from a gate or the bypass
  bool filament_unloaded = false; // only a confirmed empty path may be selected
  bool bypass_available = false;
  int bypass_return_gate = 0;   // previous gate, or gate 0 after reconnecting in bypass
  bool printing = false;       // Klipper can print directly from the bypass
  // from print_state: HH's own job state machine, not klipper's
  bool in_print = false;  // started | printing
  bool paused = false;    // paused | pause_locked, cleared by RESUME
};

#endif // __HH_BACKEND_H__
