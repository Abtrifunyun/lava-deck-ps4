#include "../http.h"

#include <curl/curl.h>

#include <cstdio>

static const size_t MAX_BODY = 16 * 1024 * 1024;

static size_t keep(char *data, size_t size, size_t count, void *user) {
    auto *body = (std::string *) user;
    if (body->size() + size * count > MAX_BODY) {
        return 0;
    }
    body->append(data, size * count);
    return size * count;
}

static int checkStop(void *user, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
    return *(const std::atomic<bool> *) user ? 1 : 0;
}

Http::Http(const std::string &certificateFile, const std::string &agentText, const std::atomic<bool> &stop)
        : certificates(certificateFile), agent(agentText), stopping(stop) {
    static const CURLcode started = curl_global_init(CURL_GLOBAL_DEFAULT);
    CURL *curl = started == CURLE_OK ? curl_easy_init() : nullptr;
    handle = curl;
    if (!curl) {
        printf("Http: cannot start\n");
        return;
    }
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 8L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 60L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(curl, CURLOPT_CAINFO, certificates.c_str());
    curl_easy_setopt(curl, CURLOPT_USERAGENT, agent.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, keep);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, checkStop);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &stopping);
}

Http::~Http() {
    if (handle) {
        curl_easy_cleanup((CURL *) handle);
    }
}

int Http::get(const std::string &url, std::string &body) {
    body.clear();
    if (!handle) {
        return 0;
    }
    auto *curl = (CURL *) handle;
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
    const CURLcode result = curl_easy_perform(curl);
    if (result != CURLE_OK) {
        if (result != CURLE_ABORTED_BY_CALLBACK) {
            printf("Http: %s\n", curl_easy_strerror(result));
        }
        return 0;
    }
    long status = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    return (int) status;
}
