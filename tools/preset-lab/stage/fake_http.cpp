#include "../../../src/http.h"
#include "../../../src/network.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>

Http::Http(const std::string &certificateFile, const std::string &agentText, const std::atomic<bool> &stop)
        : certificates(certificateFile), agent(agentText), stopping(stop) {}

Http::~Http() = default;

bool isProMode() { return getenv("STAGE_PRO") != nullptr; }

std::string localAddress() { return getenv("STAGE_OFFLINE") ? "" : "192.0.2.50"; }

int Http::get(const std::string &url, std::string &body) {
    body.clear();
    if (getenv("STAGE_OFFLINE")) return 0;
    if (url.find('"') != std::string::npos || url.find("https://") != 0) return 0;
    const std::string command = "curl.exe -s -L --max-time 60 -A \"" + agent + "\" -o stage_http.bin -w \"%{http_code}\" \"" + url + "\"";
    FILE *pipe = _popen(command.c_str(), "r");
    if (!pipe) return 0;
    char text[32] = "";
    fgets(text, sizeof text, pipe);
    _pclose(pipe);
    std::ifstream in("stage_http.bin", std::ios::binary);
    body.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    printf("HTTP %s %zu bytes %s\n", text, body.size(), url.c_str());
    return atoi(text);
}
