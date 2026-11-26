// geom.h - the one trivial geometry helper (point-in-rect) shared by
// widgets.h and text_input.h. Split into its own header purely to
// avoid those two headers needing to include each other - a two-line
// file beats a circular include.

#ifndef COACH_UI_GEOM_H
#define COACH_UI_GEOM_H

namespace coach::widgets {

inline bool PointInRect(float px, float py, float x, float y, float w, float h) {
    return px >= x && px <= x + w && py >= y && py <= y + h;
}

}  // namespace coach::widgets

#endif  // COACH_UI_GEOM_H
