// A game controller (Xbox, PlayStation or any other that macOS knows), read through GameController.framework in pad.mm.
#pragma once
enum PadButton { PB_A, PB_B, PB_X, PB_Y, PB_LB, PB_RB, PB_L3, PB_R3, PB_UP, PB_DOWN, PB_LEFT, PB_RIGHT, PB_VIEW, PB_MENU, PB_N };
struct PadState {
  bool on = false, b[PB_N] = {};
  float lx = 0, ly = 0, rx = 0, ry = 0, lt = 0, rt = 0;  // sticks: right and up are positive
};
bool padRead(PadState &s);                         // false: none is connected
void padRumble(float low, float high, float secs);  // 0..1 heavy and light motor
