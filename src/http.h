#ifndef SPIN_HTTP_H
#define SPIN_HTTP_H

#include <atomic>
#include <string>

class Http {
public:
    Http(const std::string &certificates, const std::string &agent, const std::atomic<bool> &stopping);

    ~Http();

    int get(const std::string &url, std::string &body);

private:
    void *handle = nullptr;
    std::string certificates, agent;
    const std::atomic<bool> &stopping;
};

#endif
