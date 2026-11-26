// http_client.h - the minimum HTTP client needed to talk to a local
// Ollama server: a one-shot GET (for the startup reachability/model
// check) and a streaming POST (for /api/chat's newline-delimited-JSON
// response). Not a general-purpose HTTP library - no HTTPS/TLS (never
// needed for talking to 127.0.0.1), no redirects, no cookies, no
// connection pooling. Two backends behind the same functions:
// WinHTTP on Windows (built into the OS, no extra dependency),
// raw POSIX sockets + hand-rolled HTTP/1.1 framing on Linux (chunked
// transfer-encoding included, since that's how a streaming response
// without a known Content-Length arrives).
//
// Both Get() and PostStreaming() are synchronous/blocking - callers
// that need this off the UI thread (see llm/ollama_client.cpp) run it
// on their own worker thread, the same pattern llm/ollama_client.cpp
// used for in-process inference.

#ifndef COACH_LLM_HTTP_CLIENT_H
#define COACH_LLM_HTTP_CLIENT_H

#include <functional>
#include <string>

namespace coach::llm::http {

// Synchronous GET, returns the full response body. Used for the
// one-shot "is the server up, does it have this model" check before
// starting a chat - see OllamaClient::Connect.
bool Get(const std::string& host, int port, const std::string& path, std::string& out_body,
         std::string& out_error);

// Synchronous POST with a streaming response body. on_chunk is called
// with each piece of body data as it arrives off the socket - NOT
// necessarily aligned to a single JSON object or even a single line;
// the caller (OllamaClient) buffers and re-splits on '\n' itself,
// since network reads can split a line anywhere. should_stop is
// checked between reads for cooperative cancellation (e.g. the app
// closing while a reply is still streaming in). Returns false and
// sets out_error on any connection-level failure - "can't reach the
// server" and "server returned an HTTP error status" both count.
bool PostStreaming(const std::string& host, int port, const std::string& path, const std::string& body,
                    const std::string& content_type, const std::function<void(const std::string&)>& on_chunk,
                    const std::function<bool()>& should_stop, std::string& out_error);

}  // namespace coach::llm::http

#endif  // COACH_LLM_HTTP_CLIENT_H