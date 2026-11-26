// panes_dock.cpp - the docked window: split layout, tab strips,
// drag-to-dock, dividers.

#include <algorithm>
#include <cmath>

#include "coach/app.h"

namespace coach::coach {

namespace {
constexpr float kTabH = 34.0f;
constexpr float kDiv = 5.0f;
constexpr float kMinLeafW = 260.0f;
constexpr float kMinLeafH = 170.0f;

float MinOf(float avail, float want) { return std::min(want, avail * 0.5f); }
}  // namespace

std::string AppCore::TabTitle(const Panel& p) {
    switch (p.kind) {
        case PanelKind::Sessions: return "Sessions";
        case PanelKind::Settings: return "Settings";
        case PanelKind::Session: {
            auto it = std::find_if(sessions_.begin(), sessions_.end(), [&](const data::SessionRow& r) { return r.id == p.session_id; });
            if (it == sessions_.end()) return "Session";
            auto vit = views_.find(p.session_id);
            return vit != views_.end() ? vit->second->row.title : it->title;
        }
    }
    return "";
}

// Where a session opened from the list should go: a pane that already shows sessions,
// otherwise a new pane beside the list.
DockNode* AppCore::SessionTargetLeaf() {
    DockNode* best = nullptr;
    DockNode* empty = nullptr;
    DockNode* list_leaf = nullptr;
    dock_.ForEachLeaf([&](DockNode& l) {
        bool has_session = false, has_list = false;
        for (int id : l.tabs) {
            Panel* p = dock_.Find(id);
            if (!p) continue;
            if (p->kind == PanelKind::Session) has_session = true;
            if (p->kind == PanelKind::Sessions) has_list = true;
        }
        if (has_list) list_leaf = &l;
        if (has_session && !best) best = &l;
        if (l.tabs.empty() && !empty) empty = &l;
    });
    if (best) return best;
    if (empty) return empty;
    if (list_leaf && list_leaf->tabs.size() <= 1 && list_leaf == dock_.root()) {
        DockNode* fresh = dock_.Split(list_leaf, Side::Right);
        if (dock_.root() && !dock_.root()->leaf) dock_.root()->ratio = 0.27f;
        return fresh;
    }
    if (list_leaf) return dock_.Split(list_leaf, Side::Right);
    return dock_.focused();
}

void AppCore::LayoutNode(DockNode* n, float x, float y, float w, float h) {
    n->x = x; n->y = y; n->w = w; n->h = h;
    if (n->leaf) return;
    if (n->horizontal) {
        const float avail = std::max(0.0f, w - kDiv);
        const float lo = MinOf(avail, kMinLeafW);
        const float aw = std::clamp(avail * n->ratio, lo, std::max(lo, avail - lo));
        LayoutNode(n->a.get(), x, y, aw, h);
        LayoutNode(n->b.get(), x + aw + kDiv, y, avail - aw, h);
    } else {
        const float avail = std::max(0.0f, h - kDiv);
        const float lo = MinOf(avail, kMinLeafH);
        const float ah = std::clamp(avail * n->ratio, lo, std::max(lo, avail - lo));
        LayoutNode(n->a.get(), x, y, w, ah);
        LayoutNode(n->b.get(), x, y + ah + kDiv, w, avail - ah);
    }
}

void AppCore::DrawAll(const Frame& f, float W, float H) {
    const theme::Palette& pal = *f.pal;
    leaves_.clear();
    tab_rects_.clear();
    const bool overlay = menu_.open || modal_ != ModalKind::None;
    const bool interact = !overlay && !drag_.active && !resizing_;

    f.ui->DrawRect(0, 0, W, H, pal.bg);
    LayoutNode(dock_.root(), 0, 0, W, H);
    DrawNode(f, dock_.root(), interact);
    DrawDividers(f, dock_.root(), !overlay && !drag_.active);

    // ---- tab dragging ----
    if (drag_.pending && !drag_.active) {
        if (!raw_in_.mouse_down) drag_.pending = false;
        else if (std::hypot(raw_in_.mouse_x - drag_.sx, raw_in_.mouse_y - drag_.sy) > 7.0f) { drag_.active = true; drag_.pending = false; }
    }
    if (drag_.active) DrawDragOverlay(f);

    DrawMenu(f, W, H);
    DrawModal(f, W, H);
    DrawToast(f, W, H);

    // Now that nothing points into the tree any more, apply the changes that can delete panes.
    if (!pending_close_.empty()) {
        for (int id : pending_close_) dock_.Close(id);
        pending_close_.clear();
    }
    if (pending_reset_) {
        pending_reset_ = false;
        dock_.ResetDefault();
        dock_.Open(PanelKind::Sessions);
        DockNode* right = dock_.Split(dock_.root(), Side::Right);
        dock_.root()->ratio = 0.27f;
        dock_.Focus(right);
        if (pending_reset_keep_) OpenSession(pending_reset_keep_, right);
        pending_reset_keep_ = 0;
        dock_dirty_ = true;
    }
}

void AppCore::DrawNode(const Frame& f, DockNode* n, bool interact) {
    if (n->leaf) {
        leaves_.push_back(n);
        DrawLeaf(f, n, interact);
        return;
    }
    DrawNode(f, n->a.get(), interact);
    DrawNode(f, n->b.get(), interact);
}

void AppCore::DrawDividers(const Frame& f, DockNode* n, bool interact) {
    if (!n || n->leaf) return;
    const theme::Palette& pal = *f.pal;
    float dx, dy, dw, dh;
    if (n->horizontal) { dx = n->a->x + n->a->w; dy = n->y; dw = kDiv; dh = n->h; }
    else { dx = n->x; dy = n->a->y + n->a->h; dw = n->w; dh = kDiv; }
    // The grab area is a little wider than the line.
    const float pad = 3.0f;
    bool hovered = interact && Over(raw_in_, dx - pad, dy - pad, dw + pad * 2, dh + pad * 2);
    if (hovered && raw_in_.pressed) resizing_ = n;
    const bool active = resizing_ == n;
    if (active) {
        if (!raw_in_.mouse_down) { resizing_ = nullptr; dock_dirty_ = true; }
        else if (n->horizontal) n->ratio = std::clamp((raw_in_.mouse_x - n->x) / std::max(1.0f, n->w - kDiv), 0.08f, 0.92f);
        else n->ratio = std::clamp((raw_in_.mouse_y - n->y) / std::max(1.0f, n->h - kDiv), 0.08f, 0.92f);
    }
    float t = f.hover->Track(2200000 + n->id, hovered || active, f.dt);
    ::coach::UiColor c = ::coach::LerpColor(pal.border_soft, pal.accent, active ? 1.0f : t * 0.7f);
    if (n->horizontal) f.ui->DrawRect(dx + 1.0f, dy, dw - 2.0f, dh, c);
    else f.ui->DrawRect(dx, dy + 1.0f, dw, dh - 2.0f, c);
    DrawDividers(f, n->a.get(), interact);
    DrawDividers(f, n->b.get(), interact);
}

void AppCore::DrawLeaf(const Frame& f, DockNode* leaf, bool interact) {
    const theme::Palette& pal = *f.pal;
    ::coach::UiRenderer& ui = *f.ui;
    // A press anywhere in a pane focuses it.
    if (interact && raw_in_.pressed && Over(raw_in_, leaf->x, leaf->y, leaf->w, leaf->h)) dock_.Focus(leaf);

    ui.DrawRect(leaf->x, leaf->y, leaf->w, leaf->h, pal.bg);
    DrawTabStrip(f, leaf, interact);

    ui.PushScissor(leaf->x, leaf->y + kTabH, leaf->w, leaf->h - kTabH);
    if (leaf->active >= 0 && dock_.Find(leaf->active)) DrawPanel(f, leaf, leaf->active, interact);
    else DrawEmptyLeaf(f, leaf, interact);
    ui.PopScissor();

    if (dock_.focused() == leaf && leaves_.size() > 1) {
        // thin accent line along the focused pane's top
        ui.DrawRect(leaf->x, leaf->y, leaf->w, 2.0f, pal.accent);
    }
}

void AppCore::DrawTabStrip(const Frame& f, DockNode* leaf, bool interact) {
    const theme::Palette& pal = *f.pal;
    ::coach::UiRenderer& ui = *f.ui;
    const ::coach::UiInput in = Masked(raw_in_, interact);
    const float x = leaf->x, y = leaf->y, w = leaf->w;
    ui.DrawRect(x, y, w, kTabH, pal.sidebar);
    ui.DrawRect(x, y + kTabH - 1.0f, w, 1.0f, pal.border_soft);

    // buttons on the right: split right, split down, new
    const float bs = 24.0f, bg = 2.0f;
    float bx = x + w - 6.0f - bs * 3 - bg * 2;
    const float by = y + (kTabH - bs) * 0.5f;
    struct B { int id; int kind; } buttons[3] = {{leaf->id * 10 + 1, 0}, {leaf->id * 10 + 2, 1}, {leaf->id * 10 + 3, 2}};
    for (const B& b : buttons) {
        const float px = bx + (&b - buttons) * (bs + bg);
        bool hov = Over(in, px, by, bs, bs);
        float t = f.hover->Track(2100000 + b.id, hov, f.dt);
        ui.DrawRoundedRect(px, by, bs, bs, 6.0f, ::coach::LerpColor(Alpha(pal.surface_hover, 0.0f), pal.surface_hover, t));
        ::coach::UiColor ic = ::coach::LerpColor(pal.text_muted, pal.text_primary, t);
        if (b.kind == 0) {  // two columns
            ui.DrawRoundedRectOutline(px + 5, by + 6, 14, 12, 2.0f, 1.2f, ic);
            ui.DrawRect(px + 11.5f, by + 6, 1.2f, 12, ic);
        } else if (b.kind == 1) {  // two rows
            ui.DrawRoundedRectOutline(px + 5, by + 6, 14, 12, 2.0f, 1.2f, ic);
            ui.DrawRect(px + 5, by + 11.5f, 14, 1.2f, ic);
        } else {
            ui.DrawText(px + 7.0f, by + 5.0f, "+", ic, 14.0f, Face::Bold);
        }
        if (hov && in.clicked) {
            if (b.kind == 0 || b.kind == 1) {
                DockNode* fresh = dock_.Split(leaf, b.kind == 0 ? Side::Right : Side::Bottom);
                if (fresh) { dock_.Focus(fresh); dock_dirty_ = true; }
            } else {
                DockNode* target = leaf;
                ShowMenu(px - 160.0f, by + bs + 4.0f,
                         {{"New session...", "Ctrl+N", true, false, [this] { OpenNewSessionDialog(); }},
                          {"", "", true, true, nullptr},
                          {"Sessions list", "", true, false, [this, target] { dock_.Open(PanelKind::Sessions, 0, target); dock_dirty_ = true; }},
                          {"Settings", "", true, false, [this, target] { dock_.Open(PanelKind::Settings, 0, target); dock_dirty_ = true; }}},
                         220.0f);
            }
        }
    }

    // tabs
    const float region = bx - (x + 6.0f) - 6.0f;
    float natural = 0.0f;
    std::vector<float> widths;
    for (int id : leaf->tabs) {
        Panel* p = dock_.Find(id);
        std::string title = p ? TabTitle(*p) : "";
        float tw = ui.MeasureText(title, type::kSm, Face::Regular) + 50.0f;
        widths.push_back(std::clamp(tw, 96.0f, 210.0f));
        natural += widths.back() + 2.0f;
    }
    if (natural > region && !widths.empty()) {
        float each = std::max(56.0f, region / static_cast<float>(widths.size()) - 2.0f);
        for (float& wv : widths) wv = std::min(wv, each);
    }
    float tx = x + 6.0f;
    int tab_i = 0;
    for (int id : leaf->tabs) {
        Panel* p = dock_.Find(id);
        if (!p) { ++tab_i; continue; }
        const float tw = widths[static_cast<size_t>(tab_i++)];
        const float th = kTabH - 6.0f, ty = y + 5.0f;
        const bool active = leaf->active == id;
        const bool hov = Over(in, tx, ty, tw, th);
        const bool close_hov = hov && Over(in, tx + tw - 24.0f, ty + 4.0f, 20.0f, th - 8.0f);
        float t = f.hover->Track(2000000 + id, hov, f.dt);
        ::coach::UiColor fill = active ? pal.bg : ::coach::LerpColor(Alpha(pal.surface_hover, 0.0f), pal.surface_hover, t);
        ui.DrawRoundedRect(tx, ty, tw, th + 2.0f, 8.0f, fill);
        if (active) ui.DrawRect(tx, ty + th - 6.0f, tw, 8.0f, pal.bg);  // blend the tab into the pane below

        std::string title = TabTitle(*p);
        std::string badge;
        if (p->kind == PanelKind::Session) {
            auto it = views_.find(p->session_id);
            if (it != views_.end()) badge = it->second->Busy() ? "\xE2\x97\x8F " : "";
        }
        ::coach::UiColor tc = active ? pal.text_primary : ::coach::LerpColor(pal.text_muted, pal.text_primary, t);
        if (!badge.empty()) ui.DrawText(tx + 10.0f, ty + (th - type::kSm) * 0.5f, badge, pal.accent, type::kSm);
        const float lead = badge.empty() ? 0.0f : 14.0f;
        ui.DrawText(tx + 10.0f + lead, ty + (th - type::kSm) * 0.5f, text::Ellipsize(ui, title, tw - 40.0f - lead, type::kSm, Face::Regular), tc, type::kSm,
                    active ? Face::Bold : Face::Regular);
        if (hov || active) {
            ui.DrawText(tx + tw - 19.0f, ty + (th - type::kSm) * 0.5f - 1.0f, "\xC3\x97", close_hov ? pal.danger : pal.text_faint, type::kBody);
        }
        tab_rects_.push_back({id, Rect{tx, ty, tw, th}});

        if (hov && !close_hov && in.pressed) {
            leaf->active = id;
            dock_.Focus(leaf);
            drag_.pending = true; drag_.panel = id; drag_.sx = in.mouse_x; drag_.sy = in.mouse_y;
            dock_dirty_ = true;
        }
        if (close_hov && in.clicked) { pending_close_.push_back(id); dock_dirty_ = true; break; }  // closed after the frame is drawn
        tx += tw + 2.0f;
    }
}

void AppCore::DrawPanel(const Frame& f, DockNode* leaf, int panel_id, bool interact) {
    Panel* p = dock_.Find(panel_id);
    if (!p) return;
    const float x = leaf->x, y = leaf->y + kTabH, w = leaf->w, h = leaf->h - kTabH;
    f.ui->SetCjkPreference(true);
    switch (p->kind) {
        case PanelKind::Sessions: DrawSessionsPanel(f, x, y, w, h, interact); break;
        case PanelKind::Settings: DrawSettingsPanel(f, x, y, w, h, interact); break;
        case PanelKind::Session: {
            SessionView* v = View(p->session_id);
            if (!v) { f.ui->DrawText(x + 20, y + 20, "This session no longer exists.", f.pal->text_muted, type::kBody); break; }
            f.ui->SetCjkPreference(v->lang().japanese);
            DrawSessionPane(f, *v, leaf, x, y, w, h, interact);
            break;
        }
    }
}

void AppCore::DrawEmptyLeaf(const Frame& f, DockNode* leaf, bool interact) {
    const theme::Palette& pal = *f.pal;
    ::coach::UiRenderer& ui = *f.ui;
    const ::coach::UiInput in = Masked(raw_in_, interact && Over(raw_in_, leaf->x, leaf->y, leaf->w, leaf->h));
    const float x = leaf->x, y = leaf->y + kTabH, w = leaf->w, h = leaf->h - kTabH;
    const float cw = std::min(w - 40.0f, 420.0f);
    const float cx = x + (w - cw) * 0.5f;
    float cy = y + std::max(24.0f, h * 0.18f);
    ui.SetCjkPreference(true);
    std::string head = "Nothing open here";
    ui.DrawText(cx + (cw - ui.MeasureText(head, type::kLg, Face::Bold)) * 0.5f, cy, head, pal.text_primary, type::kLg, Face::Bold);
    cy += 36.0f;
    cy += DrawWrapped(ui, cx, cy, cw, "Open a session in this pane, start a new one, or drag a tab here.", pal.text_muted, type::kBody) + 14.0f;
    if (widgets::DrawButton(ui, *f.hover, pal, Btn(2300000 + leaf->id, cx + (cw - 180.0f) * 0.5f, cy, 180, 38, "New session", widgets::ButtonStyle::Primary), in, f.dt))
        OpenNewSessionDialog();
    cy += 56.0f;
    int shown = 0;
    for (const data::SessionRow& r : sessions_) {
        if (shown >= 6 || cy + 46.0f > y + h) break;
        if (dock_.FindPanel(PanelKind::Session, r.id)) continue;
        const Language& L = FindLanguage(r.language);
        bool hov = Over(in, cx, cy, cw, 42.0f);
        float t = f.hover->Track(2310000 + static_cast<int>(r.id % 1000), hov, f.dt);
        ui.DrawRoundedRect(cx, cy, cw, 42.0f, 10.0f, ::coach::LerpColor(pal.surface, pal.surface_hover, t));
        ui.DrawText(cx + 14.0f, cy + 7.0f, text::Ellipsize(ui, r.title, cw - 28.0f, type::kSm, Face::Bold), pal.text_primary, type::kSm, Face::Bold);
        ui.DrawText(cx + 14.0f, cy + 24.0f, std::string(L.name) + " · " + L.levels[static_cast<size_t>(std::clamp(r.level_index, 0, static_cast<int>(L.levels.size()) - 1))] + " · " + InfoFor(KindFromKey(r.kind)).label,
                    pal.text_muted, type::kXs);
        if (hov && in.clicked) { OpenSession(r.id, leaf); }
        cy += 48.0f;
        ++shown;
    }
}

void AppCore::DrawDragOverlay(const Frame& f) {
    const theme::Palette& pal = *f.pal;
    ::coach::UiRenderer& ui = *f.ui;
    const float mx = raw_in_.mouse_x, my = raw_in_.mouse_y;
    DockNode* target = nullptr;
    for (DockNode* l : leaves_) if (Over(raw_in_, l->x, l->y, l->w, l->h)) target = l;

    Side side = Side::Center;
    int index = -1;
    Rect hl;
    if (target) {
        const bool in_strip = my < target->y + kTabH;
        if (in_strip) {
            side = Side::Center;
            index = 0;
            float line_x = target->x + 6.0f;
            int i = 0;
            for (int id : target->tabs) {
                for (auto& [pid, r] : tab_rects_) if (pid == id) {
                    if (mx > r.x + r.w * 0.5f) { index = i + 1; line_x = r.x + r.w + 1.0f; }
                    else if (i == 0) line_x = r.x - 1.0f;
                }
                ++i;
            }
            hl = {target->x, target->y + kTabH, target->w, target->h - kTabH};
            ui.DrawRect(line_x - 1.0f, target->y + 5.0f, 3.0f, kTabH - 10.0f, pal.accent);
        } else {
            const float cx0 = target->x, cy0 = target->y + kTabH, cw = target->w, ch = target->h - kTabH;
            const float fx = (mx - cx0) / std::max(1.0f, cw), fy = (my - cy0) / std::max(1.0f, ch);
            if (fx < 0.25f) { side = Side::Left; hl = {cx0, cy0, cw * 0.5f, ch}; }
            else if (fx > 0.75f) { side = Side::Right; hl = {cx0 + cw * 0.5f, cy0, cw * 0.5f, ch}; }
            else if (fy < 0.25f) { side = Side::Top; hl = {cx0, cy0, cw, ch * 0.5f}; }
            else if (fy > 0.75f) { side = Side::Bottom; hl = {cx0, cy0 + ch * 0.5f, cw, ch * 0.5f}; }
            else { side = Side::Center; hl = {cx0, cy0, cw, ch}; }
        }
        ui.DrawRoundedRect(hl.x + 4, hl.y + 4, hl.w - 8, hl.h - 8, 10.0f, Alpha(pal.accent, 0.20f));
        ui.DrawRoundedRectOutline(hl.x + 4, hl.y + 4, hl.w - 8, hl.h - 8, 10.0f, 2.0f, pal.accent);
    }
    if (Panel* p = dock_.Find(drag_.panel)) {
        std::string title = text::Ellipsize(ui, TabTitle(*p), 180.0f, type::kSm, Face::Bold);
        float tw = ui.MeasureText(title, type::kSm, Face::Bold) + 24.0f;
        ui.DrawShadow(mx + 12, my + 8, tw, 28, 8.0f, 10.0f, 0, 3, pal.shadow);
        ui.DrawRoundedRect(mx + 12, my + 8, tw, 28, 8.0f, pal.surface);
        ui.DrawRoundedRectOutline(mx + 12, my + 8, tw, 28, 8.0f, 1.0f, pal.accent);
        ui.DrawText(mx + 24, my + 15, title, pal.text_primary, type::kSm, Face::Bold);
    }
    if (!raw_in_.mouse_down) {  // released: drop
        if (target && dock_.Find(drag_.panel)) {
            dock_.Move(drag_.panel, target, side, index);
            dock_dirty_ = true;
        }
        drag_ = DragState{};
    }
}

}  // namespace coach::coach
