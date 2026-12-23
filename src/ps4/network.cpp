#include "../network.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

extern "C" int sceKernelIsNeoMode(void);

bool isProMode() {
    return sceKernelIsNeoMode() == 1;
}

std::string localAddress() {
    const int out = socket(AF_INET, SOCK_DGRAM, 0);
    if (out < 0) {
        return "";
    }
    sockaddr_in address{};
    address.sin_len = sizeof(address);
    address.sin_family = AF_INET;
    address.sin_port = htons(9);
    address.sin_addr.s_addr = htonl(0xC0000201);
    socklen_t length = sizeof(address);
    std::string text;
    if (connect(out, (sockaddr *) &address, sizeof(address)) == 0 && getsockname(out, (sockaddr *) &address, &length) == 0) {
        const uint32_t value = ntohl(address.sin_addr.s_addr);
        if (value != 0 && value != 0xC0000201 && value >> 24 != 127) {
            text = std::to_string(value >> 24) + "." + std::to_string(value >> 16 & 255) + "." +
                   std::to_string(value >> 8 & 255) + "." + std::to_string(value & 255);
        }
    }
    close(out);
    return text;
}
