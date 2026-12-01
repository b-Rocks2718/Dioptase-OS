/* NIGHT POST runs in user mode. The terminal owns keyboard translation and
 * restores its display after exec returns. Mouse and VGA access use the CRT
 * traps. All saves, observations, and dispatch actions run on one thread. */
#include "nightpost.h"
#include "sound.h"
#include "../crt/fcntl.h"
#include "../crt/mouse.h"
#include "../crt/print.h"
#include "../crt/ps2.h"
#include "../crt/sys.h"
#include "../crt/unistd.h"
#include "../crt/vga.h"

#define KEY_ESCAPE 27
#define KEY_TAB 9
#define RAW_RELEASE_FLAG 0x100
#define VGA_PROBE_JIFFIES 3000
#define MAX_FRAME_CATCHUP (2 * TICK_FRAMES)
#define INPUT_BUDGET 48
#define HIT_RADIUS 11
#define ALL_STAMPS ((1u << RAIL_SHIFTS) - 1u)
#define LOG_MARKER 0x80
#define FORECAST_REFRESH 4
#define TAPE_EXTENSION (10 * RAIL_HZ)
#define CAMPAIGN_TAPE_MARGIN (30 * RAIL_HZ)
#define RUN_TAPE_MARGIN (6 * RAIL_HZ)
#define CODE_DIGITS 4

static char log_path[24] = "/nightpost/dispatch.log";
static char run_path[19] = "/nightpost/run.log";
static struct Desk desk;
static struct RunRound round;
static struct RailShift practice;
static struct DispatchTape tape;
static int manual_return;
static int layout_changed = 1;
static int forecast_tick = -1;
static int forecast_dirty = 1;
static int quitting;
static int raw_keyboard;
static int partial_key = -1;
static unsigned char down[256];
static int mouse_buttons;

/* Read the route ledger; a new installation starts with every stamp blank. */
static unsigned load_log(void) {
  int fd = open_existing(log_path);
  if (fd < 0) return 0;
  unsigned char byte = 0;
  int count = read(fd, &byte, 1);
  close(fd);
  if (count != 1 || (byte & ~ALL_STAMPS) != LOG_MARKER) return 0;
  return byte & ALL_STAMPS;
}

/* Update the complete stamp mask in one byte without truncating the old log. */
static int save_log(void) {
  int fd = open(log_path);
  if (fd < 0) return 0;
  unsigned char byte = LOG_MARKER | desk.stamps;
  int written = write(fd, &byte, 1);
  int closed = close(fd);
  return written == 1 && closed == 0;
}

/* Read the complete records in the journal and skip damaged or partial receipts. */
static void load_records(void) {
  int fd = open_existing(run_path);
  if (fd < 0) return;
  unsigned char bytes[RECEIPT_BYTES];
  int filled = 0;
  for (;;) {
    int count = read(fd, bytes + filled, RECEIPT_BYTES - filled);
    if (count <= 0) break;
    filled += count;
    if (filled != RECEIPT_BYTES) continue;
    struct Receipt receipt;
    if (receipt_read(&receipt, bytes)) ledger_add(&desk.ledger, &receipt);
    filled = 0;
  }
  close(fd);
}

/* The foreground desk is the sole writer. A short write leaves only a torn
 * tail; the next write resumes at its record boundary and preserves the past. */
static int append_record(const struct Receipt *receipt) {
  int fd = open(run_path);
  if (fd < 0) return 0;
  unsigned char bytes[RECEIPT_BYTES];
  receipt_write(bytes, receipt);
  int end = seek(fd, 0, SEEK_END);
  int aligned = end - end % RECEIPT_BYTES;
  int written = -1;
  if (end >= 0 && seek(fd, aligned, SEEK_SET) == aligned) written = write(fd, bytes, RECEIPT_BYTES);
  int closed = close(fd);
  return written == RECEIPT_BYTES && closed == 0;
}

/* Advertise a ledger placement only after the entire receipt has been written. */
static void post_record(void) {
  struct Ledger updated = desk.ledger;
  if (!ledger_add(&updated, &desk.receipt)) {
    desk.record_status = 0;
  } else if (append_record(&desk.receipt)) {
    desk.ledger = updated;
    desk.record_status = 1;
  } else {
    desk.record_status = -1;
  }
}

/* Pick an unfinished shift without locking any of the routes in the ledger. */
static int next_unstamped(int start) {
  int chapter = start;
  for (int i = 0; i < RAIL_SHIFTS; ++i) {
    if (chapter >= RAIL_SHIFTS) chapter = 0;
    if (!(desk.stamps & (1u << chapter))) return chapter;
    ++chapter;
  }
  return 0;
}

/* Wait for the documented VGA frame counter before taking the terminal over. */
static int probe_vga(void) {
  unsigned before = get_vga_frame_counter();
  unsigned began = get_current_jiffies();
  while (get_vga_frame_counter() == before) {
    if (get_current_jiffies() - began >= VGA_PROBE_JIFFIES) return 0;
    sleep(1);
  }
  return 1;
}

/* Start every shift on hold so the dispatcher can inspect its timetable. */
static void prepare_route(void) {
  desk.scene = DESK_ROUTE;
  desk.paused = 1;
  desk.speed = 1;
  desk.tick_phase = 0;
  desk.focus = next_waybill(&desk.rail, -1);
  desk.cab = 0;
  desk.forecast_on = !desk.rehearsal;
  desk.recalled = 0;
  desk.recovery_tick = -1;
  desk.tape_first = 0;
  const struct RailShift *shift = desk.rail.shift;
  desk.time_span = shift->jobs[shift->job_count - 1].tick + CAMPAIGN_TAPE_MARGIN;
  if (desk.run_leg >= 0) {
    int last_due = 0;
    for (int i = 0; i < shift->job_count; ++i) {
      if (shift->jobs[i].due > last_due) last_due = shift->jobs[i].due;
    }
    desk.time_span = last_due + RUN_TAPE_MARGIN;
  }
  tape_start(&tape, &desk.rail);
  forecast_dirty = 1;
  layout_changed = 1;
}

/* Enter an authored shift from the original route ledger. */
static void open_shift(int chapter) {
  desk.chapter = chapter;
  desk.title_tutorial = 0;
  desk.district = chapter;
  desk.terrain = 0;
  desk.run_leg = -1;
  desk.suspended = 0;
  desk.rehearsal = 0;
  rail_start(&desk.rail, chapter);
  prepare_route();
}

/* Practice takes its own timetable and leaves campaign progress alone. */
static void open_tutorial(void) {
  desk.title_tutorial = 0;
  desk.district = TUTORIAL_DISTRICT;
  desk.terrain = 0;
  desk.run_leg = -1;
  desk.suspended = 0;
  desk.rehearsal = 0;
  tutorial_begin(&desk.rail, &practice);
  prepare_route();
  desk.scene = DESK_TUTORIAL;
  desk.tutorial_stage = TUTORIAL_SET_POINTS;
  desk.focus = TUTORIAL_JADE_JOB;
}

/* The initial selection invites new dispatchers to try the practical lesson. */
static void title_confirm(void) {
  if (desk.title_tutorial) open_tutorial();
  else open_shift(desk.chapter);
}

/* Practice is the first row and the last district wraps back to it. */
static void move_title_selection(int direction) {
  if (desk.title_tutorial) {
    desk.title_tutorial = 0;
    desk.chapter = direction > 0 ? 0 : RAIL_SHIFTS - 1;
  } else {
    int next = desk.chapter + direction;
    if (next < 0 || next >= RAIL_SHIFTS) desk.title_tutorial = 1;
    else desk.chapter = next;
  }
}

/* Return to the title with the last authored route still selected. */
static void open_ledger(void) {
  desk.scene = DESK_TITLE;
  layout_changed = 1;
}

/* Open the Night Run desk without discarding a suspended contract. */
static void open_run_desk(void) {
  desk.scene = DESK_RUN;
  desk.title_tutorial = 0;
  desk.code_digits = 0;
  layout_changed = 1;
}

/* Install a generated district, leaving its waybills in stable storage. */
static void open_leg(int leg) {
  desk.suspended = 0;
  sound_prime();
  desk.run_error = !run_generate(&round, desk.receipt.code, leg, sound_update);
  if (desk.run_error) {
    open_run_desk();
    return;
  }
  desk.run_leg = leg;
  desk.district = round.district;
  desk.terrain = round.terrain;
  rail_begin(&desk.rail, &round.shift);
  prepare_route();
}

/* Start a new scored run or watch its booked dispatch as a rehearsal. */
static void open_run(int rehearsal) {
  struct Receipt fresh = {desk.code, 0, 0};
  desk.receipt = fresh;
  desk.record_status = 0;
  desk.rehearsal = rehearsal;
  for (int leg = 0; leg < RUN_LEGS; ++leg) desk.leg_grade[leg] = -1;
  open_leg(0);
  if (!desk.run_error && rehearsal) desk.paused = 0;
}

/* Give the player a new choice of code using the local frame and jiffy counters. */
static void choose_code(void) {
  unsigned mix = get_current_jiffies() ^ (desk.visual_frame * 0x9E3779B1u);
  mix ^= mix >> 11;
  int code = (int)(mix % RUN_CODE_COUNT);
  desk.code = code == desk.code ? (code + 1) % RUN_CODE_COUNT : code;
  desk.code_digits = 0;
  desk.run_error = 0;
}

/* Reopen the same live tape and leave its clock on hold. */
static void resume_run(void) {
  if (!desk.suspended) return;
  desk.suspended = 0;
  desk.scene = DESK_ROUTE;
  desk.paused = 1;
  layout_changed = 1;
}

/* Return from the report to the dispatch desk with the same code visible. */
static void open_report(void) {
  desk.scene = DESK_REPORT;
  desk.suspended = 0;
  layout_changed = 1;
}

/* Keep a shift paused while the player reads the dispatch manual. */
static void toggle_manual(void) {
  if (desk.scene == DESK_MANUAL) {
    desk.scene = manual_return;
  } else {
    manual_return = desk.scene;
    desk.scene = DESK_MANUAL;
    desk.paused = 1;
  }
  layout_changed = 1;
}

/* Completed legs contribute exactly once, before the dispatcher files the receipt. */
static void finish_shift(void) {
  if (desk.run_leg >= 0) {
    desk.leg_grade[desk.run_leg] = desk.rail.on_time;
    desk.receipt.on_time += desk.rail.on_time;
    if (desk.run_leg + 1 == RUN_LEGS && !desk.rehearsal) post_record();
  } else if (desk.scene != DESK_TUTORIAL) {
    desk.stamps |= 1u << desk.chapter;
    desk.save_failed = !save_log();
  }
  sound_cue(SOUND_CLEAR);
}

/* Record safe ticks, follow the next undelivered waybill, and announce outcomes. */
static void advance_shift(void) {
  if (desk.rehearsal) run_reference(&round, &desk.rail);
  int event = rail_step(&desk.rail);
  tape_capture(&tape, &desk.rail);
  desk.tape_first = tape_floor(&tape);
  if (desk.rail.ticks >= desk.time_span) desk.time_span += TAPE_EXTENSION;
  if (desk.focus >= 0 && (desk.rail.delivered_jobs & (1u << desk.focus))) {
    desk.focus = next_waybill(&desk.rail, desk.focus);
    forecast_dirty = 1;
  }
  if (event & RAIL_EVENT_CLEAR) finish_shift();
  else if (event & RAIL_EVENT_FAULT) {
    if (desk.rail.incident.kind == RAIL_INCIDENT_DEPOT) {
      desk.recovery_tick = tape_route_tick(&tape, desk.rail.incident.first);
    }
    sound_cue(SOUND_FAULT);
  }
  else if (event & RAIL_EVENT_DELIVERY) sound_cue(SOUND_DELIVERY);
  else if (event & RAIL_EVENT_INCOMING) sound_cue(SOUND_DEPARTURE);
}

/* A scored run charges a recovery for each rewind or restart after departure. */
static void count_recovery(void) {
  if (desk.run_leg >= 0 && !desk.rehearsal && desk.receipt.recoveries < RECOVERY_LIMIT) {
    ++desk.receipt.recoveries;
  }
}

/* Jump to a safe tape position and wait for the dispatcher to try a new route. */
static void recall(int tick) {
  if (!tape_rewind(&tape, &desk.rail, tick)) return;
  count_recovery();
  desk.paused = 1;
  desk.recalled = 1;
  desk.recovery_tick = -1;
  desk.tick_phase = 0;
  desk.tape_first = tape_floor(&tape);
  if (desk.focus < 0 || (desk.rail.delivered_jobs & (1u << desk.focus))) {
    desk.focus = next_waybill(&desk.rail, -1);
  }
  forecast_dirty = 1;
  sound_cue(SOUND_RECALL);
}

/* A wrong-yard recall returns to the last snapshot that can still reach the yard. */
static void recall_shortcut(void) {
  if (desk.rail.status == RAIL_FAULT && desk.rail.incident.kind == RAIL_INCIDENT_DEPOT) {
    if (desk.recovery_tick < 0) return;
    desk.focus = desk.rail.incident.first;
    recall(desk.recovery_tick);
  } else {
    recall(desk.rail.ticks - RECALL_TICKS);
  }
}

/* Restart the same timetable without awarding credit again for a filed leg. */
static void replay_shift(void) {
  if (desk.run_leg < 0) {
    open_shift(desk.chapter);
  } else if (desk.rail.status != RAIL_CLEAR) {
    if (desk.rail.ticks) count_recovery();
    rail_begin(&desk.rail, &round.shift);
    prepare_route();
  }
}

/* Run, retry, or advance using the same action on the clock and Enter key. */
static void route_confirm(void) {
  if (desk.rail.status == RAIL_CLEAR) {
    if (desk.run_leg >= 0) {
      if (desk.run_leg + 1 < RUN_LEGS) open_leg(desk.run_leg + 1);
      else open_report();
    } else if (desk.chapter + 1 < RAIL_SHIFTS) open_shift(desk.chapter + 1);
    else open_ledger();
  } else if (desk.rail.status == RAIL_FAULT) {
    replay_shift();
  } else {
    desk.paused = !desk.paused;
    desk.recalled = 0;
  }
}

/* Preserve a partly played contract when its operator goes back to the desk. */
static void leave_route(void) {
  if (desk.run_leg < 0) {
    open_ledger();
  } else if (desk.run_leg + 1 == RUN_LEGS && desk.rail.status == RAIL_CLEAR) {
    open_report();
  } else {
    desk.suspended = 1;
    open_run_desk();
  }
}

/* Only a conductor at the controls can move the levers during a scored shift. */
static void toggle_lever(int junction, int signal) {
  if (desk.rehearsal) return;
  int teaching = desk.scene == DESK_TUTORIAL;
  if (teaching) {
    if (desk.tutorial_stage != TUTORIAL_SET_POINTS || junction != TUTORIAL_EXIT_SWITCH) junction = -1;
    if (desk.tutorial_stage != TUTORIAL_RELEASE || signal != TUTORIAL_JADE_SIGNAL) signal = -1;
  }
  if (junction >= 0 && rail_switch(&desk.rail, junction)) {
    sound_cue(SOUND_SWITCH);
    forecast_dirty = 1;
    if (teaching) desk.tutorial_stage = TUTORIAL_WAIT;
  } else if (signal >= 0 && rail_signal(&desk.rail, signal)) {
    sound_cue(SOUND_SIGNAL);
    forecast_dirty = 1;
    if (teaching) {
      desk.tutorial_stage = TUTORIAL_DELIVER;
      desk.paused = 0;
    }
  }
}

/* The highlighted tutorial button uses the same levers as the map. */
static void tutorial_confirm(void) {
  if (desk.rail.status == RAIL_CLEAR) open_shift(desk.chapter);
  else if (desk.rail.status == RAIL_FAULT) open_tutorial();
  else if (desk.tutorial_stage == TUTORIAL_SET_POINTS) toggle_lever(TUTORIAL_EXIT_SWITCH, -1);
  else if (desk.tutorial_stage == TUTORIAL_RELEASE) toggle_lever(-1, TUTORIAL_JADE_SIGNAL);
  else desk.paused = !desk.paused;
}

/* The cab shares the current clock and follows the selected waybill. */
static void toggle_cab(void) {
  if (desk.focus < 0 && !desk.cab) return;
  desk.cab = !desk.cab;
  layout_changed = 1;
}

/* Show all departures and due times in one place while the railway waits. */
static void open_manifest(void) {
  desk.manifest_job = desk.focus >= 0 ? desk.focus : 0;
  for (int i = 0; i < desk.rail.shift->job_count; ++i) {
    if (desk.rail.delivered_jobs & (1u << i)) {
      desk.manifest_arrival[i] = desk.rail.arrival_ticks[i];
    } else {
      desk.manifest_arrival[i] = green_arrival(&desk.rail, i);
    }
  }
  desk.scene = DESK_MANIFEST;
  desk.paused = 1;
  layout_changed = 1;
}

/* Return with the selected live or pending train under the map's sight. */
static void close_manifest(int follow, int cab) {
  if (follow && !(desk.rail.delivered_jobs & (1u << desk.manifest_job))) {
    desk.focus = desk.manifest_job;
    desk.cab = cab;
    forecast_dirty = 1;
  }
  desk.scene = DESK_ROUTE;
  layout_changed = 1;
}

/* Preview the selected order with the other waybills and signals as set. */
static void preview_card(void) {
  struct RailState copy = desk.rail;
  if (desk.cards.count) copy.orders[desk.focus] = desk.cards.cards[desk.card_index].order;
  trace_waybill(&desk.card_preview.trace, &copy, desk.focus);
  forecast_incident(&desk.card_preview.incident, &copy, TRAFFIC_PREVIEW_TICKS);
}

/* Hold the clock so the route starts from the same place until it is filed. */
static void open_route_card(void) {
  if (desk.rehearsal || desk.focus < 0 || desk.rail.status != RAIL_RUNNING) return;
  route_cards_make(&desk.cards, &desk.rail, desk.focus);
  desk.card_index = desk.cards.current < 0 ? 0 : desk.cards.current;
  desk.paused = 1;
  desk.scene = DESK_PLAN;
  preview_card();
  layout_changed = 1;
}

/* Walk the alternatives in either direction without changing the railway. */
static void cycle_card(int step) {
  if (desk.cards.count < 2) return;
  desk.card_index = (desk.card_index + step + desk.cards.count) % desk.cards.count;
  preview_card();
  sound_cue(SOUND_SWITCH);
}

/* Return to the board or cab while the clock remains held. */
static void close_route_card(void) {
  desk.scene = DESK_ROUTE;
  forecast_dirty = 1;
  layout_changed = 1;
}

/* Filing or withdrawing an order only affects the selected waybill. */
static void file_route_card(int withdraw) {
  if (!withdraw && !desk.cards.count) return;
  if (withdraw && !desk.rail.orders[desk.focus]) return;
  desk.rail.orders[desk.focus] = withdraw ? 0 : desk.cards.cards[desk.card_index].order;
  sound_cue(SOUND_SWITCH);
  close_route_card();
}

/* Route cards are handled separately from the physical levers. */
static void card_key(int key) {
  if (key == KEY_LEFT || key == KEY_UP) cycle_card(-1);
  else if (key == KEY_RIGHT || key == KEY_DOWN) cycle_card(1);
  else if (key == KEY_ENTER) file_route_card(0);
  else if (key == KEY_BACKSPACE) file_route_card(1);
  else if (key == KEY_ESCAPE || key == 'p') close_route_card();
}

/* Scroll the manifest even after the selected waybill has been stamped. */
static void manifest_key(int key) {
  int count = desk.rail.shift->job_count;
  if (key == KEY_UP) desk.manifest_job = (desk.manifest_job + count - 1) % count;
  else if (key == KEY_DOWN || key == KEY_TAB) desk.manifest_job = (desk.manifest_job + 1) % count;
  else if (key == KEY_ENTER) close_manifest(1, 0);
  else if (key == 'p' && !desk.rehearsal && desk.rail.status == RAIL_RUNNING &&
           !(desk.rail.delivered_jobs & (1u << desk.manifest_job))) {
    close_manifest(1, 0);
    open_route_card();
  } else if (key == 'c') close_manifest(1, 1);
  else if (key == KEY_ESCAPE || key == 'b') close_manifest(0, 0);
}

/* Enter a four-digit code or select one of the scored runs. */
static void run_desk_key(int key) {
  if (key == KEY_ESCAPE) open_ledger();
  else if (key == KEY_ENTER || key == ' ') open_run(0);
  else if (key == 'd') open_run(1);
  else if (key == 'c') resume_run();
  else if (key == 'n') choose_code();
  else if (key == KEY_BACKSPACE) {
    desk.code /= 10;
    if (desk.code_digits > 0) --desk.code_digits;
    else desk.code_digits = CODE_DIGITS - 1;
  } else if (key >= '0' && key <= '9') {
    if (!desk.code_digits || desk.code_digits == CODE_DIGITS) {
      desk.code = 0;
      desk.code_digits = 0;
    }
    desk.code = desk.code * 10 + key - '0';
    ++desk.code_digits;
    desk.run_error = 0;
  }
}

/* Route controls also work while the player is looking out the cab window. */
static void route_key(int key) {
  if (key == KEY_ESCAPE && desk.cab) toggle_cab();
  else if (key == KEY_ESCAPE) leave_route();
  else if (key == 'r') replay_shift();
  else if (key == 'u') recall_shortcut();
  else if (key == 'c') toggle_cab();
  else if (key == 'b') open_manifest();
  else if (key == 'p') open_route_card();
  else if (key == KEY_TAB) {
    desk.focus = next_waybill(&desk.rail, desk.focus);
    forecast_dirty = 1;
  } else if (key == 'v') {
    desk.forecast_on = !desk.forecast_on;
    forecast_dirty = 1;
  } else if (key == KEY_ENTER || key == ' ') route_confirm();
  else if (desk.rail.status == RAIL_RUNNING) {
    if (key == 'x') desk.speed = 3 - desk.speed;
    else if (key == '.' && desk.paused) {
      desk.tick_phase = 0;
      desk.recalled = 0;
      advance_shift();
    } else if (key >= '1' && key <= '9') {
      toggle_lever(key - '1', -1);
    } else {
      for (int sig = 0; sig < desk.rail.shift->signal_count; ++sig) {
        if (key == relay_key(sig)) toggle_lever(-1, sig);
      }
    }
  }
}

/* Practice exposes each lever only when the player has a reason to use it. */
static void tutorial_key(int key) {
  if (key == KEY_ESCAPE) open_ledger();
  else if (key == 'r') open_tutorial();
  else if (key == '1' + TUTORIAL_EXIT_SWITCH) toggle_lever(TUTORIAL_EXIT_SWITCH, -1);
  else if (key == relay_key(TUTORIAL_JADE_SIGNAL)) toggle_lever(-1, TUTORIAL_JADE_SIGNAL);
  else if (key == KEY_ENTER || (key == ' ' &&
           (desk.tutorial_stage == TUTORIAL_WAIT || desk.tutorial_stage == TUTORIAL_DELIVER))) {
    tutorial_confirm();
  }
}

/* Interpret one key press in the visible scene. */
static void handle_key(int key) {
  if (key == 'q') {
    quitting = 1;
    return;
  }
  if (key == 'm') {
    sound_toggle();
    return;
  }
  if (key == 'h' || (desk.scene == DESK_MANUAL &&
                    (key == KEY_ENTER || key == KEY_ESCAPE))) {
    toggle_manual();
    return;
  }
  if (desk.scene == DESK_TITLE) {
    if (key == 'n') open_run_desk();
    else if (key == 't') open_tutorial();
    else if (key == KEY_ENTER || key == ' ') title_confirm();
    else if (key == KEY_UP || key == KEY_LEFT) move_title_selection(-1);
    else if (key == KEY_DOWN || key == KEY_RIGHT) move_title_selection(1);
    else if (key >= '1' && key < '1' + RAIL_SHIFTS) open_shift(key - '1');
  } else if (desk.scene == DESK_TUTORIAL) {
    tutorial_key(key);
  } else if (desk.scene == DESK_RUN) {
    run_desk_key(key);
  } else if (desk.scene == DESK_REPORT) {
    if (key == KEY_ENTER || key == KEY_ESCAPE || key == ' ') open_run_desk();
    else if (key == 's' && desk.record_status < 0) post_record();
  } else if (desk.scene == DESK_ROUTE) {
    route_key(key);
  } else if (desk.scene == DESK_MANIFEST) {
    manifest_key(key);
  } else if (desk.scene == DESK_PLAN) {
    card_key(key);
  }
}

/* Process native release records once so host key repeat cannot flap levers. */
static void raw_event(int key, int release) {
  if (release) down[key] = 0;
  else if (!down[key]) {
    down[key] = 1;
    handle_key(key);
  }
}

/* Preserve the first byte of a raw terminal record across short reads. */
static void poll_keyboard(void) {
  for (int i = 0; i < INPUT_BUDGET && !quitting; ++i) {
    int count = fd_bytes_available(STDIN);
    if (count < 0) {
      int event = getkey();
      if (!event) return;
      raw_event(event & 255, event & RAW_RELEASE_FLAG);
    } else {
      unsigned char byte;
      if (count == 0 || read(STDIN, &byte, 1) != 1) return;
      if (!raw_keyboard) handle_key(byte == '\n' ? KEY_ENTER : byte);
      else if (partial_key < 0) partial_key = byte;
      else {
        raw_event(partial_key, byte);
        partial_key = -1;
      }
    }
  }
}

/* Constrain the relative mouse pointer to pixels represented by the board. */
static int clamp_position(int x, int limit) {
  if (x < 0) return 0;
  if (x >= limit) return limit - 1;
  return x;
}

/* A click selects the closest lever, including closely spaced sidings. */
static void click_lever(int x, int y) {
  const struct RailShift *shift = desk.rail.shift;
  int nearest = -1;
  int distance = HIT_RADIUS * HIT_RADIUS;
  for (int i = 0; i < shift->node_count; ++i) {
    const struct RailNode *node = shift->nodes + i;
    if (node->junction < 0 && node->signal < 0) continue;
    int dx = x - node->x;
    int dy = y - node->y;
    int squared = dx * dx + dy * dy;
    if (squared < distance) {
      nearest = i;
      distance = squared;
    }
  }
  if (nearest >= 0) {
    const struct RailNode *node = shift->nodes + nearest;
    toggle_lever(node->junction, node->signal);
  }
}

/* A receipt can be clicked to bring its code back to the dispatch desk. */
static void click_run_desk(int x, int y) {
  if (x >= RECORD_LEFT && x < RECORD_LEFT + RECORD_WIDTH && y >= RECORD_TOP) {
    int index = (y - RECORD_TOP) / RECORD_ROW;
    if (index < desk.ledger.count) {
      desk.code = desk.ledger.best[index].code;
      desk.code_digits = 0;
      desk.run_error = 0;
    }
  }
  if (x < SEED_BUTTON_X || x >= SEED_BUTTON_X + SEED_BUTTON_W) return;
  if (y >= SEED_BUTTON_Y && y < SEED_BUTTON_Y + SEED_BUTTON_H) choose_code();
  else if (y >= RUN_START_Y && y < RUN_START_Y + RUN_ACTION_H) open_run(0);
  else if (y >= RUN_WATCH_Y && y < RUN_WATCH_Y + RUN_ACTION_H) open_run(1);
  else if (y >= RUN_RESUME_Y && y < RUN_RESUME_Y + RUN_ACTION_H) resume_run();
}

/* Let a mouse-only dispatcher use the lesson, including its exit and retry. */
static void click_tutorial(int x, int y) {
  if (x >= CLOCK_X && x < CLOCK_X + CLOCK_WIDTH && y >= CLOCK_Y && y < CLOCK_Y + CLOCK_HEIGHT) {
    tutorial_confirm();
  } else if (y >= TUTORIAL_FOOTER_Y && y < DESK_HEIGHT && x >= TUTORIAL_RESTART_X && x < 313) {
    if (x >= TUTORIAL_TITLE_X) open_ledger();
    else open_tutorial();
  } else {
    click_lever(x, y);
  }
}

/* Dispatch clicks in the active scene using the same actions as the keys. */
static void click_desk(int x, int y) {
  if (desk.scene == DESK_MANUAL) {
    toggle_manual();
  } else if (desk.scene == DESK_TITLE) {
    if (x >= MENU_X && x < MENU_X + MENU_WIDTH && y >= MENU_TOP &&
        y < MENU_TOP + MENU_ROW * RAIL_SHIFTS) {
      open_shift((y - MENU_TOP) / MENU_ROW);
    } else if (x >= MENU_X && x < MENU_X + MENU_WIDTH && y >= TUTORIAL_BUTTON_Y &&
               y < TUTORIAL_BUTTON_Y + TUTORIAL_BUTTON_H) {
      open_tutorial();
    } else if (x >= MENU_X && x < MENU_X + MENU_WIDTH && y >= RUN_BUTTON_Y &&
               y < RUN_BUTTON_Y + RUN_BUTTON_H) {
      open_run_desk();
    } else if (y >= 207 && x < 147) {
      title_confirm();
    } else if (y >= 207 && x >= MENU_X) {
      toggle_manual();
    }
  } else if (desk.scene == DESK_TUTORIAL) {
    click_tutorial(x, y);
  } else if (desk.scene == DESK_RUN) {
    click_run_desk(x, y);
  } else if (desk.scene == DESK_REPORT) {
    if (y >= 190) open_run_desk();
  } else if (desk.scene == DESK_MANIFEST) {
    if (x >= 23 && x <= 297 && y >= MANIFEST_TOP) {
      int entry = (y - MANIFEST_TOP) / MANIFEST_ROW;
      if (entry < desk.rail.shift->job_count) {
        desk.manifest_job = entry;
        close_manifest(1, 0);
      } else if (y >= 193) close_manifest(0, 0);
    }
  } else if (desk.scene == DESK_PLAN) {
    if (x < CLOCK_X || x >= CLOCK_X + CLOCK_WIDTH) return;
    if (y >= CARD_ARROWS_Y && y < CARD_ARROWS_Y + CARD_ARROWS_H) {
      if (x < CLOCK_X + CARD_ARROW_W) cycle_card(-1);
      else if (x >= CLOCK_X + CLOCK_WIDTH - CARD_ARROW_W) cycle_card(1);
    } else if (y >= CARD_FILE_Y && y < CARD_FILE_Y + CARD_ACTION_H) {
      file_route_card(0);
    } else if (y >= CARD_CLEAR_Y && y < CARD_CLEAR_Y + CARD_ACTION_H) {
      file_route_card(1);
    } else if (y >= CLOCK_Y && y < CLOCK_Y + CLOCK_HEIGHT) {
      close_route_card();
    }
  } else if (x >= CLOCK_X && x < CLOCK_X + CLOCK_WIDTH &&
             y >= CLOCK_Y && y < CLOCK_Y + CLOCK_HEIGHT) {
    route_confirm();
  } else if (x >= CLOCK_X && x < CLOCK_X + CLOCK_WIDTH && y >= FOCUS_Y && y < FOCUS_Y + FOCUS_H) {
    toggle_cab();
  } else if (x >= CLOCK_X && x < CLOCK_X + CLOCK_WIDTH &&
             y >= CARD_BUTTON_Y && y < CARD_BUTTON_Y + CARD_BUTTON_H) {
    open_route_card();
  } else if (x >= CLOCK_X && x < CLOCK_X + CLOCK_WIDTH && y >= 39 && y < 61) {
    open_manifest();
  } else if (x >= CLOCK_X && x < CLOCK_X + CLOCK_WIDTH && y >= 64 && y < 110) {
    int job = desk.rail.next_job + (y - 64) / 12;
    if (job < desk.rail.shift->job_count) {
      desk.focus = job;
      forecast_dirty = 1;
    }
  } else if (x >= TAPE_LEFT && x < TAPE_LEFT + TAPE_WIDTH &&
             y >= TAPE_TOP && y < TAPE_TOP + TAPE_HEIGHT && (desk.paused || desk.rail.status == RAIL_FAULT)) {
    int tick = (x - TAPE_LEFT) * desk.time_span / (TAPE_WIDTH - 1);
    int oldest_x = desk.tape_first * (TAPE_WIDTH - 1) / desk.time_span;
    if (x - TAPE_LEFT >= oldest_x) recall(tick);
  } else if (!desk.cab && desk.rail.status == RAIL_RUNNING) {
    int job = desk_waybill_at(&desk, x, y);
    if (job >= 0) {
      desk.focus = job;
      forecast_dirty = 1;
    } else {
      click_lever(x, y);
    }
  }
}

/* Accumulate relative screen-pixel motion and click only on make edges. */
static void poll_mouse(void) {
  for (int i = 0; i < INPUT_BUDGET; ++i) {
    unsigned event = getmouse();
    if (!event) return;
    desk.mouse_visible = 1;
    desk.mouse_x = clamp_position(desk.mouse_x + MOUSE_DX(event), DESK_WIDTH * 2);
    desk.mouse_y = clamp_position(desk.mouse_y + MOUSE_DY(event), DESK_HEIGHT * 2);
    int buttons = MOUSE_BUTTONS(event);
    if ((buttons & MOUSE_BUTTON_LEFT) && !(mouse_buttons & MOUSE_BUTTON_LEFT)) {
      click_desk(desk.mouse_x >> 1, desk.mouse_y >> 1);
    }
    mouse_buttons = buttons;
  }
}

/* Keep the timetable proportional to VGA frames, with bounded catch-up when
 * foreground rendering briefly misses a beat. Hold freezes even interpolation. */
static void run_clock(unsigned frames) {
  if ((desk.scene != DESK_ROUTE && desk.scene != DESK_TUTORIAL) || desk.paused ||
      desk.rail.status != RAIL_RUNNING) return;
  if (frames > MAX_FRAME_CATCHUP) frames = MAX_FRAME_CATCHUP;
  desk.tick_phase += (int)frames * desk.speed;
  while (desk.tick_phase >= TICK_FRAMES && desk.rail.status == RAIL_RUNNING) {
    desk.tick_phase -= TICK_FRAMES;
    advance_shift();
  }
  if (desk.rail.status != RAIL_RUNNING) desk.tick_phase = 0;
}

/* Refresh immediately after a lever change and at a lower cadence in motion. */
static void update_forecast(void) {
  if ((desk.scene != DESK_ROUTE && desk.scene != DESK_TUTORIAL) || !desk.forecast_on ||
      desk.rail.status != RAIL_RUNNING) return;
  int elapsed = desk.rail.ticks - forecast_tick;
  if (!forecast_dirty && elapsed < FORECAST_REFRESH && !(desk.paused && elapsed)) return;
  forecast_make(&desk.forecast, &desk.rail, desk.focus);
  forecast_release(&desk.release, &desk.rail, &desk.forecast.trace, desk.focus);
  forecast_tick = desk.rail.ticks;
  forecast_dirty = 0;
  if (desk.scene == DESK_TUTORIAL && desk.tutorial_stage == TUTORIAL_WAIT &&
      tutorial_release_clear(&desk.release)) {
    desk.tutorial_stage = TUTORIAL_RELEASE;
    desk.paused = 1;
    desk.tick_phase = 0;
  }
}

/* Let the wheels go quiet in the cab on red, while holding, and at the platform. */
static void update_sound_context(void) {
  int pace = 0;
  int district = -1;
  if (desk.scene == DESK_ROUTE || desk.scene == DESK_MANIFEST || desk.scene == DESK_PLAN ||
      desk.scene == DESK_TUTORIAL) {
    district = desk.district;
    if (desk.cab && !desk.paused && desk.rail.status == RAIL_RUNNING) {
      const struct RailTrain *train = train_for_job(&desk.rail, desk.focus);
      if (train && !train->waiting) pace = desk.rail.shift->jobs[train->job].express ? 2 : 1;
    }
  }
  sound_context(district, pace);
}

/* Enter the foreground desk, then hand keyboard, display, and PCM back on exit. */
int main(void) {
  if (!probe_vga()) {
    puts("nightpost: VGA frame clock did not advance; boot with VGA enabled\n");
    return 1;
  }
  puts("\x1b[?25l\x1b[2J");
  raw_keyboard = set_keyboard_raw(1) == 0;
  if (!desk_open()) {
    if (raw_keyboard) set_keyboard_raw(0);
    return 1;
  }
  desk.stamps = load_log();
  load_records();
  desk.chapter = next_unstamped(0);
  desk.title_tutorial = !desk.stamps && !desk.ledger.count;
  desk.run_leg = -1;
  desk.mouse_x = TILE_ROW_WIDTH * TILE_HEIGHT / 2;
  desk.mouse_y = TILE_COL_HEIGHT * TILE_HEIGHT / 2;
  open_ledger();
  choose_code();
  sound_start();
  unsigned frame = get_vga_frame_counter();
  while (!quitting) {
    unsigned now = get_vga_frame_counter();
    run_clock(now - frame);
    frame = now;
    desk.visual_frame = now;
    poll_keyboard();
    poll_mouse();
    desk.muted = sound_muted();
    if (quitting) break;
    update_forecast();
    update_sound_context();
    if (layout_changed) {
      layout_changed = 0;
      sound_prime();
      desk_scene(&desk);
      frame = get_vga_frame_counter();
    }
    desk_draw(&desk);
    sound_update();
    do {
      sleep(1);
    } while (get_vga_frame_counter() == frame);
  }
  sound_stop();
  if (raw_keyboard) set_keyboard_raw(0);
  if (desk.save_failed && !save_log()) {
    puts("nightpost: could not write /nightpost/dispatch.log; check SD1\n");
  }
  if (desk.record_status < 0) {
    post_record();
    if (desk.record_status < 0) puts("nightpost: could not write /nightpost/run.log; check SD1\n");
  }
  return 0;
}
