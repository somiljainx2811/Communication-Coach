// ollama_client.h - talks to a locally running `ollama serve`
// (default 127.0.0.1:11434): lists installed models, and streams chat
// replies on a worker thread so the UI never blocks.
//
// One OllamaClient per open session: each keeps its own conversation,
// so several sessions can sit in different panes without sharing
// context. Each turn sends the (refreshed) system prompt plus the most
// recent messages only, so a long session never overflows the model's
// context window and silently loses the instructions.
//
// Replies can be constrained to a JSON schema (Ollama's structured
// outputs). That is what makes small local models reliable: the
// structure is guaranteed, and the app draws it natively instead of
// parsing Markdown that a 3B model may or may not have produced.

#ifndef COACH_LLM_OLLAMA_CLIENT_H
#define COACH_LLM_OLLAMA_CLIENT_H

#include <atomic>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace coach::llm {

struct ChatMsg {
    std::string role;  // "user" | "assistant"
    std::string content;
};

struct TurnOptions {
    std::string schema_json;  // "" = free text; otherwise a JSON schema the reply must follow
    double temperature = 0.5;
    int num_predict = 1800;
    int num_ctx = 8192;
};

class OllamaClient {
public:
    OllamaClient() = default;
    ~OllamaClient();
    OllamaClient(const OllamaClient&) = delete;
    OllamaClient& operator=(const OllamaClient&) = delete;

    void SetEndpoint(const std::string& host, int port);
    const std::string& host() const { return host_; }
    int port() const { return port_; }

    // GET /api/tags: checks the server is reachable and refreshes AvailableModels().
    bool Probe();
    const std::vector<std::string>& AvailableModels() const { return models_; }

    // Probe() + verify `model` is installed; on success the client is ready to chat with it.
    bool Connect(const std::string& model);
    // Select a model without contacting the server (the caller already knows it is installed).
    void UseModel(const std::string& model);
    bool IsLoaded() const { return connected_; }
    const std::string& model() const { return model_; }

    // Replaces the remembered conversation (used to resume a saved session).
    void SetHistory(std::vector<ChatMsg> history);

    // Starts a turn on the worker thread. No-op if busy or not connected.
    void SendTurn(const std::string& system_prompt, const std::string& user_text, const TurnOptions& options);

    bool IsGenerating() const { return generating_.load(); }
    void CancelGeneration();
    void ResetConversation();

    // Call once per frame: returns text received since the last call and
    // sets *done = true on the single frame a turn finishes.
    std::string PollDelta(bool* done);

    std::string LastError() const;

private:
    void GenerateThreadMain(std::string system_prompt, std::string user_text, TurnOptions options);
    std::string BuildRequest(const std::string& system_prompt, const TurnOptions& options, bool plain_json) const;
    void SetError(const std::string& message);

    std::string host_ = "127.0.0.1";
    int port_ = 11434;
    std::string model_;
    std::vector<std::string> models_;
    bool connected_ = false;

    std::deque<ChatMsg> history_;  // user/assistant turns only

    std::thread worker_;
    mutable std::mutex mutex_;
    std::string pending_delta_;  // guarded by mutex_
    std::string last_error_;     // guarded by mutex_
    std::atomic<bool> generating_{false};
    std::atomic<bool> turn_done_{false};
    std::atomic<bool> stop_requested_{false};    // shutting down / resetting
    std::atomic<bool> cancel_requested_{false};  // user pressed Stop
};

}  // namespace coach::llm

#endif  // COACH_LLM_OLLAMA_CLIENT_H
