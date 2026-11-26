#include "llm/http_client.h"

#include <algorithm>
#include <cctype>
#include <cstring>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <winhttp.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/types.h>
#include <unistd.h>
#endif

namespace coach::llm::http {

#if defined(_WIN32)

namespace {

std::wstring ToWide(const std::string& s) {
    if (s.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring out(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), len);
    return out;
}

std::string LastErrorMessage(const char* what) {
    DWORD err = GetLastError();
    return std::string(what) + " failed (WinHTTP error " + std::to_string(err) + ")";
}

// Shared by Get() and PostStreaming() - opens a session+connection,
// sends the request, and hands every received chunk of body data to
// on_chunk as it arrives. method is "GET" or "POST"; body/content_type
// only matter for POST (pass "" for a GET).
bool DoRequest(const std::string& host, int port, const std::string& method, const std::string& path,
                const std::string& body, const std::string& content_type,
                const std::function<void(const std::string&)>& on_chunk,
                const std::function<bool()>& should_stop, int* out_status, std::string& out_error) {
    HINTERNET session = WinHttpOpen(L"CoachCoach/1.0", WINHTTP_ACCESS_TYPE_NO_PROXY, WINHTTP_NO_PROXY_NAME,
                                     WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) {
        out_error = LastErrorMessage("WinHttpOpen");
        return false;
    }

    HINTERNET connect = WinHttpConnect(session, ToWide(host).c_str(), static_cast<INTERNET_PORT>(port), 0);
    if (!connect) {
        out_error = LastErrorMessage("WinHttpConnect");
        WinHttpCloseHandle(session);
        return false;
    }

    HINTERNET request = WinHttpOpenRequest(connect, ToWide(method).c_str(), ToWide(path).c_str(), nullptr,
                                            WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                            0 /* plain http, no WINHTTP_FLAG_SECURE */);
    if (!request) {
        out_error = LastErrorMessage("WinHttpOpenRequest");
        WinHttpCloseHandle(connect);
        WinHttpCloseHandle(session);
        return false;
    }

    if (!content_type.empty()) {
        std::wstring header = L"Content-Type: " + ToWide(content_type);
        WinHttpAddRequestHeaders(request, header.c_str(), static_cast<DWORD>(-1), WINHTTP_ADDREQ_FLAG_ADD);
    }

    BOOL sent = WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                                    body.empty() ? WINHTTP_NO_REQUEST_DATA : const_cast<char*>(body.data()),
                                    static_cast<DWORD>(body.size()), static_cast<DWORD>(body.size()), 0);
    bool ok = sent && WinHttpReceiveResponse(request, nullptr);
    if (!ok) {
        out_error = LastErrorMessage(sent ? "WinHttpReceiveResponse" : "WinHttpSendRequest");
        WinHttpCloseHandle(request);
        WinHttpCloseHandle(connect);
        WinHttpCloseHandle(session);
        return false;
    }

    if (out_status) {
        DWORD status = 0, status_size = sizeof(status);
        WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             WINHTTP_HEADER_NAME_BY_INDEX, &status, &status_size, WINHTTP_NO_HEADER_INDEX);
        *out_status = static_cast<int>(status);
    }

    DWORD available = 0;
    while (WinHttpQueryDataAvailable(request, &available) && available > 0) {
        std::string buf(available, '\0');
        DWORD read = 0;
        if (!WinHttpReadData(request, buf.data(), available, &read)) {
            out_error = LastErrorMessage("WinHttpReadData");
            WinHttpCloseHandle(request);
            WinHttpCloseHandle(connect);
            WinHttpCloseHandle(session);
            return false;
        }
        buf.resize(read);
        on_chunk(buf);
        if (should_stop && should_stop()) break;
    }

    WinHttpCloseHandle(request);
    WinHttpCloseHandle(connect);
    WinHttpCloseHandle(session);
    return true;
}

}  // namespace

bool Get(const std::string& host, int port, const std::string& path, std::string& out_body,
         std::string& out_error) {
    int status = 0;
    bool ok = DoRequest(
        host, port, "GET", path, "", "",
        [&out_body](const std::string& chunk) { out_body += chunk; }, nullptr, &status, out_error);
    if (ok && status >= 400) {
        out_error = "HTTP " + std::to_string(status);
        return false;
    }
    return ok;
}

bool PostStreaming(const std::string& host, int port, const std::string& path, const std::string& body,
                    const std::string& content_type, const std::function<void(const std::string&)>& on_chunk,
                    const std::function<bool()>& should_stop, std::string& out_error) {
    int status = 0;
    bool ok = DoRequest(host, port, "POST", path, body, content_type, on_chunk, should_stop, &status, out_error);
    if (ok && status >= 400) {
        out_error = "HTTP " + std::to_string(status);
        return false;
    }
    return ok;
}

#else  // ---------------------------------------------------------- POSIX

namespace {

// Buffers bytes read off the socket so callers can ask for "a line"
// or "exactly N bytes" without worrying that a single recv() might
// split a chunk-size line, a header, or a chunk body in the middle -
// TCP makes no promise that message boundaries survive across reads.
class SocketReader {
public:
    explicit SocketReader(int fd) : fd_(fd) {}

    // Reads up to (and consuming) the next "\r\n", returning the line
    // without the terminator. Returns false on EOF/error before a
    // full line arrived.
    bool ReadLine(std::string& out) {
        out.clear();
        for (;;) {
            size_t pos = buf_.find("\r\n", scan_from_);
            if (pos != std::string::npos) {
                out = buf_.substr(0, pos);
                buf_.erase(0, pos + 2);
                scan_from_ = 0;
                return true;
            }
            scan_from_ = buf_.size() >= 1 ? buf_.size() - 1 : 0;
            if (!Fill()) return false;
        }
    }

    // Reads exactly n bytes (appended to out, not replacing it).
    bool ReadExact(size_t n, std::string& out) {
        while (buf_.size() < n) {
            if (!Fill()) return false;
        }
        out.append(buf_, 0, n);
        buf_.erase(0, n);
        scan_from_ = 0;
        return true;
    }

    // Drains whatever's left in the buffer (used for the read-until-
    // EOF framing, when there's neither Content-Length nor chunked
    // encoding), then keeps reading off the socket until it closes,
    // handing each piece to on_chunk.
    void DrainToEof(const std::function<void(const std::string&)>& on_chunk,
                     const std::function<bool()>& should_stop) {
        if (!buf_.empty()) {
            on_chunk(buf_);
            buf_.clear();
        }
        char raw[4096];
        for (;;) {
            ssize_t n = recv(fd_, raw, sizeof(raw), 0);
            if (n < 0 && errno == EINTR) continue;
            if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
                if (should_stop && should_stop()) return;
                continue;
            }
            if (n <= 0) return;
            on_chunk(std::string(raw, static_cast<size_t>(n)));
            if (should_stop && should_stop()) return;
        }
    }

private:
    bool Fill() {
        char raw[4096];
        ssize_t n;
        for (;;) {
            n = recv(fd_, raw, sizeof(raw), 0);
            if (n < 0 && errno == EINTR) continue;
            // SO_RCVTIMEO expired with no data (model still thinking):
            // keep waiting unless the caller asked us to stop.
            if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
                if (stop_ && stop_()) return false;
                continue;
            }
            break;
        }
        if (n <= 0) return false;
        buf_.append(raw, static_cast<size_t>(n));
        return true;
    }

public:
    void SetStopCheck(std::function<bool()> stop) { stop_ = std::move(stop); }

private:
    std::function<bool()> stop_;

    int fd_;
    std::string buf_;
    size_t scan_from_ = 0;
};

std::string ToLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

bool SendAll(int fd, const std::string& data) {
    size_t sent = 0;
    while (sent < data.size()) {
        // MSG_NOSIGNAL: if Ollama drops the connection mid-request, report
        // an error instead of letting SIGPIPE kill the whole app.
        ssize_t n = send(fd, data.data() + sent, data.size() - sent, MSG_NOSIGNAL);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return false;
        sent += static_cast<size_t>(n);
    }
    return true;
}

// Parses "HTTP/1.1 200 OK" -> 200. Returns -1 on a malformed line.
int ParseStatusCode(const std::string& status_line) {
    size_t first_space = status_line.find(' ');
    if (first_space == std::string::npos) return -1;
    size_t second_space = status_line.find(' ', first_space + 1);
    std::string code = status_line.substr(first_space + 1, second_space - first_space - 1);
    if (code.empty() || !std::all_of(code.begin(), code.end(), [](unsigned char c) { return std::isdigit(c); })) {
        return -1;
    }
    return std::stoi(code);
}

// Reads the response's status line + headers, determines the body
// framing (chunked / Content-Length / read-to-EOF per RFC 7230), and
// streams the body to on_chunk accordingly - the shared core of both
// Get() and PostStreaming() once the request itself has been sent.
bool ReadResponse(SocketReader& reader, const std::function<void(const std::string&)>& on_chunk,
                   const std::function<bool()>& should_stop, int* out_status, std::string& out_error) {
    std::string status_line;
    if (!reader.ReadLine(status_line)) {
        out_error = "connection closed before a response arrived (is Ollama running?)";
        return false;
    }
    int status = ParseStatusCode(status_line);
    if (out_status) *out_status = status;

    bool chunked = false;
    long content_length = -1;
    std::string header_line;
    while (reader.ReadLine(header_line) && !header_line.empty()) {
        std::string lower = ToLower(header_line);
        if (lower.rfind("transfer-encoding:", 0) == 0 && lower.find("chunked") != std::string::npos) {
            chunked = true;
        } else if (lower.rfind("content-length:", 0) == 0) {
            content_length = std::stol(header_line.substr(header_line.find(':') + 1));
        }
    }

    if (chunked) {
        for (;;) {
            std::string size_line;
            if (!reader.ReadLine(size_line)) {
                out_error = "connection closed mid-chunk";
                return false;
            }
            // A chunk-size line can have "; extensions" after the hex
            // size (rare in practice, but part of the spec) - only the
            // part before ';' is the size.
            size_t semi = size_line.find(';');
            std::string hex = semi == std::string::npos ? size_line : size_line.substr(0, semi);
            long chunk_size = 0;
            try {
                chunk_size = std::stol(hex, nullptr, 16);
            } catch (...) {
                out_error = "malformed chunk size: \"" + size_line + "\"";
                return false;
            }
            if (chunk_size == 0) {
                // Final chunk - consume any trailer headers up to the
                // blank line, then done.
                std::string trailer;
                while (reader.ReadLine(trailer) && !trailer.empty()) { /* discard */
                }
                break;
            }
            std::string data;
            if (!reader.ReadExact(static_cast<size_t>(chunk_size), data)) {
                out_error = "connection closed before a full chunk arrived";
                return false;
            }
            std::string crlf;
            reader.ReadExact(2, crlf);  // each chunk is followed by a bare \r\n
            on_chunk(data);
            if (should_stop && should_stop()) return true;
        }
    } else if (content_length >= 0) {
        std::string data;
        if (!reader.ReadExact(static_cast<size_t>(content_length), data)) {
            out_error = "connection closed before the full response body arrived";
            return false;
        }
        on_chunk(data);
    } else {
        reader.DrainToEof(on_chunk, should_stop);
    }

    return true;
}

bool DoRequest(const std::string& host, int port, const std::string& method, const std::string& path,
                const std::string& body, const std::string& content_type,
                const std::function<void(const std::string&)>& on_chunk,
                const std::function<bool()>& should_stop, int* out_status, std::string& out_error) {
    // Resolve with getaddrinfo and try every address in turn. On Fedora
    // (and most modern distros) "localhost" resolves to ::1 first, while
    // Ollama listens on 127.0.0.1 by default - so a single hard-coded
    // AF_INET inet_pton lookup would fail for "localhost" and a
    // single-address lookup would fail for the IPv6 entry. Dotted IPv4
    // like the default 127.0.0.1 still works exactly as before.
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* results = nullptr;
    const std::string port_str = std::to_string(port);
    int gai = getaddrinfo(host.c_str(), port_str.c_str(), &hints, &results);
    if (gai != 0 || !results) {
        out_error = "couldn't resolve host \"" + host + "\": " + gai_strerror(gai);
        return false;
    }

    int fd = -1;
    for (addrinfo* ai = results; ai; ai = ai->ai_next) {
        int candidate = socket(ai->ai_family, ai->ai_socktype | SOCK_CLOEXEC, ai->ai_protocol);
        if (candidate < 0) continue;
        if (connect(candidate, ai->ai_addr, ai->ai_addrlen) == 0) {
            fd = candidate;
            break;
        }
        close(candidate);
    }
    freeaddrinfo(results);

    if (fd < 0) {
        out_error = "couldn't connect to " + host + ":" + port_str + " (is Ollama running? try: ollama serve, or "
                    "systemctl status ollama)";
        return false;
    }

    std::string request = method + " " + path + " HTTP/1.1\r\n";
    request += "Host: " + host + "\r\n";
    request += "Connection: close\r\n";  // simplest correct framing - one request per socket, no keep-alive bookkeeping
    if (!content_type.empty()) request += "Content-Type: " + content_type + "\r\n";
    if (!body.empty()) request += "Content-Length: " + std::to_string(body.size()) + "\r\n";
    request += "\r\n";
    request += body;

    if (!SendAll(fd, request)) {
        out_error = "failed sending request to " + host + ":" + std::to_string(port);
        close(fd);
        return false;
    }

    // Wake up every 250ms while waiting for data so a Stop request is
    // noticed even if the model hasn't produced a token yet.
    timeval rcv_timeout{};
    rcv_timeout.tv_sec = 0;
    rcv_timeout.tv_usec = 250 * 1000;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &rcv_timeout, sizeof(rcv_timeout));

    SocketReader reader(fd);
    reader.SetStopCheck(should_stop);
    bool ok = ReadResponse(reader, on_chunk, should_stop, out_status, out_error);
    close(fd);
    return ok;
}

}  // namespace

bool Get(const std::string& host, int port, const std::string& path, std::string& out_body,
         std::string& out_error) {
    int status = 0;
    bool ok = DoRequest(
        host, port, "GET", path, "", "",
        [&out_body](const std::string& chunk) { out_body += chunk; }, nullptr, &status, out_error);
    if (ok && status >= 400) {
        out_error = "HTTP " + std::to_string(status);
        return false;
    }
    return ok;
}

bool PostStreaming(const std::string& host, int port, const std::string& path, const std::string& body,
                    const std::string& content_type, const std::function<void(const std::string&)>& on_chunk,
                    const std::function<bool()>& should_stop, std::string& out_error) {
    int status = 0;
    bool ok = DoRequest(host, port, "POST", path, body, content_type, on_chunk, should_stop, &status, out_error);
    if (ok && status >= 400) {
        out_error = "HTTP " + std::to_string(status);
        return false;
    }
    return ok;
}

#endif  // _WIN32

}  // namespace coach::llm::http