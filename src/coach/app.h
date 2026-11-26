// app.h - the whole application: sessions, the docked window layout,
// dialogs, settings, and the glue between the UI and the model / voice.
//
// Drawing is split across app.cpp (state, input, settings) and panes.cpp
// (the dock, session panes, session list, settings page and dialogs).

#ifndef COACH_COACH_APP_H
#define COACH_COACH_APP_H

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "coach/dock.h"
#include "coach/session.h"
#include "coach/ui_common.h"
#include "data/database.h"
#include "llm/ollama_client.h"
#include "speech/voice.h"

namespace coach::coach {

struct MenuItem {
    std::string label, hint;
    bool enabled = true;
    bool separator = false;
    std::function<void()> action;
};
struct Menu {
    bool open = false;
    float x = 0, y = 0, w = 240;
    std::vector<MenuItem> items;
    bool just_opened = false;
};

enum class ModalKind { None, NewSession, Rename, ConfirmDelete };

struct NewSessionForm {
    int lang = 0, kind = 0, level = 0, dialect = 0;
    widgets::TextEditSession title;
    widgets::ScrollState scroll;
};

struct DragState {
    bool pending = false, active = false;
    int panel = 0;
    float sx = 0, sy = 0;
};

class AppCore {
public:
    AppCore();
    ~AppCore();

    bool Init(const std::string& data_dir, const std::string& exe_dir);
    void Shutdown();

    // One frame: updates sessions and draws everything into `ui`.
    void RunFrame(::coach::UiRenderer& ui, const ::coach::UiInput& in, double wheel, float dt);

    // Input routing from the window layer.
    widgets::TextEditSession* Focus() { return focus_; }
    void Submit();   // Enter in a text box
    bool RecallLastMessage();  // Up arrow in an empty composer: bring back your last message
    void Escape();   // Esc: closes menus and dialogs
    void ToggleTheme();
    void OpenNewSessionDialog();
    void CloseActiveTab();
    void ExportActive(bool markdown);
    bool ModalOpen() const { return modal_ != ModalKind::None; }

    theme::ThemeState& theme() { return theme_; }
    bool dark() const { return theme_.mode() == theme::Mode::Dark; }
    bool DarkSetting() { return db_.GetSetting("theme", "dark") != "light"; }

private:
    friend struct PaneDrawer;

    // --- state (app.cpp) ---
    void Reconnect();
    std::string ModelFor(const std::string& lang);
    void RefreshSessions();
    SessionView* View(int64_t id);
    SessionView* ActiveView();
    int64_t CreateSession(const std::string& lang, Kind kind, int level, const std::string& dialect, const std::string& title);
    void OpenSession(int64_t id, DockNode* into = nullptr);
    void DeleteSession(int64_t id);
    void Toast(const std::string& text);
    void SaveLayout();
    void ShowMenu(float x, float y, std::vector<MenuItem> items, float w = 240);
    void ProcessEvents(SessionView& v, int entry_index, std::vector<Event>& events);
    DockNode* SessionTargetLeaf();
    void RunAgain(SessionView& v);
    std::string TabTitle(const Panel& p);

    // --- drawing (panes.cpp) ---
    void DrawAll(const Frame& f, float W, float H);
    void LayoutNode(DockNode* n, float x, float y, float w, float h);
    void DrawNode(const Frame& f, DockNode* n, bool interact);
    void DrawLeaf(const Frame& f, DockNode* leaf, bool interact);
    void DrawTabStrip(const Frame& f, DockNode* leaf, bool interact);
    void DrawPanel(const Frame& f, DockNode* leaf, int panel_id, bool interact);
    void DrawEmptyLeaf(const Frame& f, DockNode* leaf, bool interact);
    void DrawDividers(const Frame& f, DockNode* n, bool interact);
    void DrawDragOverlay(const Frame& f);
    void DrawSessionPane(const Frame& f, SessionView& v, DockNode* leaf, float x, float y, float w, float h, bool interact);
    float DrawStart(const Frame& f, SessionView& v, float x, float y, float w, bool draw, const ::coach::UiInput& in);
    float DrawRoleplaySetup(const Frame& f, SessionView& v, float x, float y, float w, bool draw, const ::coach::UiInput& in);
    float DrawActionBar(const Frame& f, SessionView& v, float x, float y, float w, bool draw, const ::coach::UiInput& in);
    float DrawEntry(const Frame& f, SessionView& v, size_t index, float x, float y, float w, bool draw, const ::coach::UiInput& in,
                    float view_top, float view_bottom);
    void DrawSessionsPanel(const Frame& f, float x, float y, float w, float h, bool interact);
    void DrawSettingsPanel(const Frame& f, float x, float y, float w, float h, bool interact);
    void DrawModal(const Frame& f, float W, float H);
    void DrawMenu(const Frame& f, float W, float H);
    void DrawToast(const Frame& f, float W, float H);
    bool DrawField(const Frame& f, widgets::TextEditSession& s, float x, float y, float w, float h, const std::string& placeholder,
                   const ::coach::UiInput& in);
    void SessionHeaderMenus(SessionView& v, float x, float y);

    // --- members ---
    std::string data_dir_, exe_dir_;
    data::Database db_;
    llm::OllamaClient conn_;
    speech::VoiceService voice_;
    Services svc_;
    theme::ThemeState theme_;
    Dock dock_;
    std::vector<data::SessionRow> sessions_;
    std::map<int64_t, std::unique_ptr<SessionView>> views_;
    widgets::HoverAnimator hover_;
    widgets::ScrollPanel scroller_;

    widgets::TextEditSession* focus_ = nullptr;
    widgets::TextEditSession* press_focus_ = nullptr;   // field pressed this frame
    widgets::TextEditSession* pane_focus_ = nullptr;    // composer of the pane pressed this frame

    std::vector<std::string> models_;
    bool ollama_ok_ = false;
    std::string ollama_error_;
    double next_probe_ = 0.0;
    double next_refresh_ = 0.0;
    double clock_ = 0.0;

    Menu menu_;
    ModalKind modal_ = ModalKind::None;
    ModalKind last_modal_ = ModalKind::None;   // to ignore the click that opened a dialog
    NewSessionForm form_;
    widgets::TextEditSession rename_field_;
    int64_t modal_session_ = 0;

    std::string toast_;
    float toast_time_ = 0.0f;

    DragState drag_;
    DockNode* resizing_ = nullptr;
    bool dock_dirty_ = false;
    std::vector<int> pending_close_;   // structural dock changes wait until the frame is drawn:
    bool pending_reset_ = false;       // deleting a pane while it is being drawn would be a use-after-free
    int64_t pending_reset_keep_ = 0;
    std::vector<std::pair<int, Rect>> tab_rects_;      // this frame: panel id -> rect
    std::vector<DockNode*> leaves_;                   // this frame
    std::map<int, widgets::ScrollState> panel_scroll_; // sessions / settings pages
    std::string list_filter_;                          // language code or ""
    std::string settings_voice_lang_ = "en";
    float list_scroll_unused_ = 0;
    ::coach::UiInput raw_in_;
    double wheel_ = 0.0;
};

}  // namespace coach::coach

#endif  // COACH_COACH_APP_H
