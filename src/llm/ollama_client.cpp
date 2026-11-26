#include "llm/ollama_client.h"

#include <algorithm>

#include "llm/http_client.h"
#include "json.hpp"

namespace coach::llm {

namespace {
using nlohmann::json;
// Most recent user/assistant messages sent with each request (the system prompt is always sent in addition).
constexpr size_t kMaxHistoryMessages = 8;

std::string Lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
}  // namespace

OllamaClient::~OllamaClient() {
    stop_requested_ = true;
    if (worker_.joinable()) worker_.join();
}

void OllamaClient::SetError(const std::string& message) {
    std::lock_guard<std::mutex> lock(mutex_);
    last_error_ = message;
}

std::string OllamaClient::LastError() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return last_error_;
}

void OllamaClient::SetEndpoint(const std::string& host, int port) {
    host_ = host;
    port_ = port;
}

bool OllamaClient::Probe() {
    SetError("");
    models_.clear();
    std::string body, error;
    if (!http::Get(host_, port_, "/api/tags", body, error)) {
        SetError(error);
        return false;
    }
    json tags = json::parse(body, nullptr, false);
    if (tags.is_discarded()) {
        SetError("couldn't parse the /api/tags response");
        return false;
    }
    if (tags.contains("models") && tags["models"].is_array()) {
        for (const json& entry : tags["models"]) {
            std::string name = entry.value("name", entry.value("model", ""));
            if (!name.empty()) models_.push_back(name);
        }
    }
    return true;
}

bool OllamaClient::Connect(const std::string& model) {
    ResetConversation();
    connected_ = false;
    model_.clear();
    if (!Probe()) return false;
    if (std::find(models_.begin(), models_.end(), model) == models_.end()) {
        SetError("model \"" + model + "\" is not installed - run: ollama pull " + model);
        return false;
    }
    model_ = model;
    connected_ = true;
    return true;
}

void OllamaClient::UseModel(const std::string& model) {
    model_ = model;
    connected_ = !model.empty();
}

void OllamaClient::SetHistory(std::vector<ChatMsg> history) {
    if (generating_.load()) return;
    history_.assign(history.begin(), history.end());
}

std::string OllamaClient::BuildRequest(const std::string& system_prompt, const TurnOptions& options,
                                       bool plain_json) const {
    json messages = json::array();
    messages.push_back({{"role", "system"}, {"content", system_prompt}});
    size_t first = history_.size() > kMaxHistoryMessages ? history_.size() - kMaxHistoryMessages : 0;
    while (first < history_.size() && history_[first].role != "user") ++first;  // the window must start with a user turn
    for (size_t i = first; i < history_.size(); ++i) messages.push_back({{"role", history_[i].role}, {"content", history_[i].content}});

    json request = {
        {"model", model_},
        {"messages", messages},
        {"stream", true},
        {"keep_alive", "30m"},
        {"options", {{"temperature", options.temperature}, {"min_p", 0.05}, {"num_ctx", options.num_ctx},
                     {"num_predict", options.num_predict}}},
    };
    if (!options.schema_json.empty()) {
        if (plain_json) {
            request["format"] = "json";
        } else {
            json schema = json::parse(options.schema_json, nullptr, false);
            request["format"] = schema.is_discarded() ? json("json") : schema;
        }
    }
    return request.dump();
}

void OllamaClient::SendTurn(const std::string& system_prompt, const std::string& user_text, const TurnOptions& options) {
    if (!IsLoaded() || IsGenerating()) return;
    if (worker_.joinable()) worker_.join();  // the previous turn's thread, already finished
    history_.push_back({"user", user_text});
    {
        std::lock_guard<std::mutex> lock(mutex_);
        pending_delta_.clear();
        last_error_.clear();
    }
    turn_done_ = false;
    stop_requested_ = false;
    cancel_requested_ = false;
    generating_ = true;
    worker_ = std::thread(&OllamaClient::GenerateThreadMain, this, system_prompt, user_text, options);
}

void OllamaClient::GenerateThreadMain(std::string system_prompt, std::string /*user_text*/, TurnOptions options) {
    std::string response;
    auto should_stop = [this]() { return stop_requested_.load() || cancel_requested_.load(); };

    // Two attempts at most: a server too old for JSON schemas rejects the
    // request, in which case we ask for plain JSON mode instead.
    for (int attempt = 0; attempt < 2; ++attempt) {
        const bool plain_json = attempt == 1;
        std::string body = BuildRequest(system_prompt, options, plain_json);
        std::string line_buffer;
        std::string server_error;

        auto handle_line = [&](const std::string& line) {
            if (line.empty()) return;
            json obj = json::parse(line, nullptr, false);
            if (obj.is_discarded() || !obj.is_object()) return;
            if (obj.contains("message") && obj["message"].is_object() && obj["message"].contains("content") &&
                obj["message"]["content"].is_string()) {
                std::string piece = obj["message"]["content"].get<std::string>();
                if (!piece.empty()) {
                    response += piece;
                    std::lock_guard<std::mutex> lock(mutex_);
                    pending_delta_ += piece;
                }
            }
            if (obj.contains("error") && obj["error"].is_string()) server_error = obj["error"].get<std::string>();
        };
        auto on_chunk = [&](const std::string& chunk) {
            line_buffer += chunk;
            size_t pos;
            while ((pos = line_buffer.find('\n')) != std::string::npos) {
                handle_line(line_buffer.substr(0, pos));
                line_buffer.erase(0, pos + 1);
            }
        };

        std::string error;
        bool ok = http::PostStreaming(host_, port_, "/api/chat", body, "application/json", on_chunk, should_stop, error);
        if (!line_buffer.empty()) handle_line(line_buffer);

        if (!server_error.empty()) error = server_error;
        const bool schema_rejected = !ok && response.empty() && !options.schema_json.empty() && attempt == 0 &&
                                     (Lower(error).find("format") != std::string::npos ||
                                      Lower(error).find("schema") != std::string::npos ||
                                      error == "HTTP 400");
        if (schema_rejected && !should_stop()) continue;  // retry in plain JSON mode
        if (!ok || !server_error.empty()) SetError(error);
        break;
    }

    if (!stop_requested_.load()) {
        if (!response.empty()) history_.push_back({"assistant", response});
        else if (!history_.empty() && history_.back().role == "user") history_.pop_back();  // no reply: no dangling turn
    }
    generating_ = false;
    turn_done_ = true;
}

void OllamaClient::CancelGeneration() {
    if (generating_.load()) cancel_requested_ = true;
}

void OllamaClient::ResetConversation() {
    stop_requested_ = true;
    if (worker_.joinable()) worker_.join();
    history_.clear();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        pending_delta_.clear();
    }
    generating_ = false;
    turn_done_ = false;
    stop_requested_ = false;
    cancel_requested_ = false;
}

std::string OllamaClient::PollDelta(bool* done) {
    std::lock_guard<std::mutex> lock(mutex_);
    // Read the done flag before taking the text: the worker appends text first and
    // sets the flag last, so when done is true every delta is already pending.
    bool finished = turn_done_.exchange(false);
    std::string out;
    out.swap(pending_delta_);
    if (done) *done = finished;
    return out;
}

}  // namespace coach::llm
