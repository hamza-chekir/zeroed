// What the player sees while the sensitivity test runs. Included by screens.cpp.
static void tuneHud(double dt, float show) {
  const float cx = VW / 2, cy = VH / 2; tune::Hud h = tune::hud(); grad(cx - 360, 0, 360, 104, 0x00000000, 0x00000098, true); grad(cx, 0, 360, 104, 0x00000098, 0x00000000, true);
  static std::string lab; if (lab != h.label) { lab = h.label; mark(id_("drill")); } double lt = since(id_("drill")); Layer drop(0, (show - 1) * 110); textFx(HUGE_, 46, cx, 50, h.label, INK, CENTER, DROP, lt, .014f); { Layer l(0, (1 - easeOut(ramp01(lt, .1, .4))) * 8, ramp01(lt, .1, .3)); shadowText(TXT, 16, cx, 74, h.note, 0xc6caccff, CENTER); } float w = 420, p = w * spring(id_("tprog"), tune::progress(), 10, 0); rect(cx - w / 2, 88, w, 4, 0xffffff30, 2); rect(cx - w / 2, 88, p, 4, T(), 2); glow(cx - w / 2 + p, 90, 22, alpha(T(), .7f));
  shadowText(BIG, 30, 40, VH - 48, "Sensitivity test", INK); shadowText(TXT, 15, 40, VH - 26, "Step " + std::to_string(h.block) + " of " + std::to_string(h.total), 0xc6caccff);
  if (h.hi > 0) { char b[64]; snprintf(b, 64, "Your best is between %.0f and %.0f cm", h.lo, h.hi); shadowText(TXT, 15, 150, VH - 26, b, 0xc6caccff); }
  drawCrosshair(cx, cy); hitMark(dt); countIn("Shoot fast, but don't miss on purpose. Esc to pause");
}
