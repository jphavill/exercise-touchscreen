#include "ui.h"

#include "overlays/offline_modal.h"
#include "screens/dashboard/dashboard_screen.h"
#include "screens/workout/workout_screen.h"
#include "screens/workout_selection/workout_selection_screen.h"

#ifndef LV_CONF_INCLUDE_SIMPLE
#define LV_CONF_INCLUDE_SIMPLE
#endif

#include <lvgl.h>

static DashboardScreen s_dashboard;
static WorkoutSelectionScreen s_workoutSelection;
static WorkoutScreen s_workout;
static WorkoutRoutine s_uiWorkoutRoutines[kMaxWorkouts];
static uint8_t s_uiWorkoutRoutineCount = 0;

static ui_action_callback_t s_refreshCallback = nullptr;

enum class UiPage {
  Dashboard,
  WorkoutSelection,
  Workout,
};

static UiPage s_currentPage = UiPage::Dashboard;

static constexpr uint16_t kNavAnimMs = 240;
static constexpr uint16_t kNavTransitionGuardMs = 80;
static uint32_t s_transitionUntilTick = 0;

static bool ui_transition_active_now() {
  return static_cast<int32_t>(s_transitionUntilTick - lv_tick_get()) > 0;
}

static void mark_transition_active(uint16_t durationMs) {
  s_transitionUntilTick = lv_tick_get() + durationMs + kNavTransitionGuardMs;
}

static lv_obj_t* page_screen(UiPage page) {
  switch (page) {
    case UiPage::Dashboard:
      return s_dashboard.root;
    case UiPage::WorkoutSelection:
      return s_workoutSelection.root;
    case UiPage::Workout:
      return s_workout.root;
  }
  return nullptr;
}

static void show_page(UiPage page, bool forward) {
  lv_obj_t* next = page_screen(page);
  if (next == nullptr || page == s_currentPage) {
    return;
  }

  const lv_scr_load_anim_t anim = forward ? LV_SCR_LOAD_ANIM_MOVE_LEFT : LV_SCR_LOAD_ANIM_MOVE_RIGHT;
  lv_scr_load_anim(next, anim, kNavAnimMs, 0, false);
  mark_transition_active(kNavAnimMs);
  s_currentPage = page;
}

static void on_refresh_action() {
  if (s_refreshCallback != nullptr) {
    s_refreshCallback();
  }
}

static void on_dashboard_gesture(lv_event_t* e) {
  if (lv_event_get_code(e) != LV_EVENT_GESTURE) {
    return;
  }

  lv_indev_t* indev = lv_event_get_indev(e);
  if (indev == nullptr) {
    indev = lv_indev_get_act();
  }

  if (indev != nullptr && lv_indev_get_gesture_dir(indev) == LV_DIR_LEFT) {
    show_page(UiPage::WorkoutSelection, true);
    lv_indev_wait_release(indev);
  }
}

static void on_workout_selection_gesture(lv_event_t* e) {
  if (lv_event_get_code(e) != LV_EVENT_GESTURE) {
    return;
  }

  lv_indev_t* indev = lv_event_get_indev(e);
  if (indev == nullptr) {
    indev = lv_indev_get_act();
  }

  if (indev != nullptr && lv_indev_get_gesture_dir(indev) == LV_DIR_RIGHT) {
    show_page(UiPage::Dashboard, false);
    lv_indev_wait_release(indev);
  }
}

static void on_workout_selected(const WorkoutRoutine& routine) {
  workout_screen_stop(s_workout);
  workout_screen_set_routine(s_workout, routine);
  show_page(UiPage::Workout, true);
  workout_screen_start(s_workout);
}

static void on_workout_back(lv_event_t* e) {
  if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
    workout_screen_stop(s_workout);
    show_page(UiPage::WorkoutSelection, false);
  }
}

static void on_workout_finished() {
  workout_screen_stop(s_workout);
  show_page(UiPage::Dashboard, false);
}

void ui_init() {
  s_dashboard = dashboard_screen_create(on_dashboard_gesture, on_refresh_action);

  s_workoutSelection = workout_selection_screen_create(nullptr, 0,
                                                       on_workout_selection_gesture,
                                                       on_workout_selected);

  s_workout = workout_screen_create(on_workout_back, on_workout_finished);

  lv_scr_load(s_dashboard.root);
  s_currentPage = UiPage::Dashboard;
}

void ui_show_dashboard() {
  if (s_dashboard.root == nullptr) {
    return;
  }
  ui_hide_offline();
  lv_scr_load(s_dashboard.root);
  s_transitionUntilTick = lv_tick_get();
  s_currentPage = UiPage::Dashboard;
}

void ui_show_offline() {
  offline_modal_show(on_refresh_action);
}

void ui_hide_offline() {
  offline_modal_hide();
}

void ui_set_today(uint16_t todayCount) {
  dashboard_screen_set_today(s_dashboard, todayCount);
}

void ui_set_goal(uint16_t dailyGoal) {
  dashboard_screen_set_goal(s_dashboard, dailyGoal);
}

void ui_set_year(uint32_t yearTotal) {
  dashboard_screen_set_year(s_dashboard, yearTotal);
}

void ui_set_heatmap(const DayEntry days[30]) {
  dashboard_screen_set_heatmap(s_dashboard, days);
}

void ui_set_all(const PullupDashboardData& data) {
  dashboard_screen_set_all(s_dashboard, data);
}

void ui_set_workouts(const WorkoutRoutine* routines, uint8_t routineCount) {
  // Rebuilding this screen deletes the old root, so only do it while it is hidden and stable.
  if (!ui_can_sync_workout_list()) {
    return;
  }

  s_uiWorkoutRoutineCount = 0;

  if (routines != nullptr) {
    const uint8_t copyCount = routineCount > kMaxWorkouts ? kMaxWorkouts : routineCount;
    for (uint8_t i = 0; i < copyCount; i++) {
      s_uiWorkoutRoutines[i] = routines[i];
    }
    s_uiWorkoutRoutineCount = copyCount;
  }

  lv_obj_t* oldRoot = s_workoutSelection.root;
  s_workoutSelection = workout_selection_screen_create(
      s_uiWorkoutRoutineCount == 0 ? nullptr : s_uiWorkoutRoutines, s_uiWorkoutRoutineCount,
      on_workout_selection_gesture, on_workout_selected);

  if (s_currentPage == UiPage::WorkoutSelection) {
    lv_scr_load(s_workoutSelection.root);
  }

  if (oldRoot != nullptr) {
    lv_obj_del(oldRoot);
  }
}

bool ui_is_workout_running() {
  return workout_screen_is_running(s_workout);
}

bool ui_is_workout_page_active() {
  return s_currentPage == UiPage::Workout;
}

bool ui_should_keep_display_awake() {
  return s_currentPage == UiPage::Workout && s_workout.routine != nullptr && !s_workout.isFinished;
}

bool ui_can_sync_workout_list() {
  return s_currentPage == UiPage::Dashboard && !ui_transition_active_now() &&
         !workout_screen_is_running(s_workout);
}

void ui_set_refresh_callback(ui_action_callback_t callback) {
  s_refreshCallback = callback;
}
