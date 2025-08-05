#include <iostream>
#include <string>
#include <sstream>
#include <thread>
#include <vector>
#include <atomic>
#include <cstring>
#include <csignal>
#include <stdint.h>
#include <gst/gst.h>
#include <gst/app/gstappsink.h>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "Ws2_32.lib")
#else
#include <unistd.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#endif

#define PORT 3000
std::atomic<bool> running{true};

void handle_sigint(int) {
    running = false;
    std::cout << "Stopping server...\n";
}

const std::string base64_chars =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
    "abcdefghijklmnopqrstuvwxyz"
    "0123456789+/";

std::string base64Encode(const unsigned char* data, size_t len) {
    std::string out;
    int i = 0;
    unsigned char a3[3];
    unsigned char a4[4];

    while (len--) {
        a3[i++] = *(data++);
        if (i == 3) {
            a4[0] = (a3[0] & 0xfc) >> 2;
            a4[1] = ((a3[0] & 0x03) << 4) + ((a3[1] & 0xf0) >> 4);
            a4[2] = ((a3[1] & 0x0f) << 2) + ((a3[2] & 0xc0) >> 6);
            a4[3] = a3[2] & 0x3f;
            for (i = 0; i < 4; ++i)
                out += base64_chars[a4[i]];
            i = 0;
        }
    }

    if (i) {
        for (int j = i; j < 3; j++)
            a3[j] = '\0';

        a4[0] = (a3[0] & 0xfc) >> 2;
        a4[1] = ((a3[0] & 0x03) << 4) + ((a3[1] & 0xf0) >> 4);
        a4[2] = ((a3[1] & 0x0f) << 2) + ((a3[2] & 0xc0) >> 6);
        a4[3] = a3[2] & 0x3f;

        for (int j = 0; j < i + 1; j++)
            out += base64_chars[a4[j]];
        while (i++ < 3)
            out += '=';
    }

    return out;
}

typedef struct {
    uint32_t state[5];
    uint32_t count[2];
    uint8_t buffer[64];
} SHA1_CTX;

#define rol(value, bits) (((value) << (bits)) | ((value) >> (32 - (bits))))

void SHA1Transform(uint32_t state[5], const uint8_t buffer[64]) {
    uint32_t a, b, c, d, e, t, W[80];

    for (int i = 0; i < 16; ++i) {
        W[i] = (buffer[i*4] << 24) | (buffer[i*4+1] << 16) |
               (buffer[i*4+2] << 8) | (buffer[i*4+3]);
    }
    for (int i = 16; i < 80; ++i)
        W[i] = rol(W[i-3] ^ W[i-8] ^ W[i-14] ^ W[i-16], 1);

    a = state[0]; b = state[1]; c = state[2];
    d = state[3]; e = state[4];

    for (int i = 0; i < 80; ++i) {
        if (i < 20)
            t = rol(a,5) + ((b & c) | ((~b) & d)) + e + W[i] + 0x5A827999;
        else if (i < 40)
            t = rol(a,5) + (b ^ c ^ d) + e + W[i] + 0x6ED9EBA1;
        else if (i < 60)
            t = rol(a,5) + ((b & c) | (b & d) | (c & d)) + e + W[i] + 0x8F1BBCDC;
        else
            t = rol(a,5) + (b ^ c ^ d) + e + W[i] + 0xCA62C1D6;

        e = d; d = c; c = rol(b, 30); b = a; a = t;
    }

    state[0] += a; state[1] += b;
    state[2] += c; state[3] += d; state[4] += e;
}

void SHA1Init(SHA1_CTX *ctx) {
    ctx->state[0] = 0x67452301;
    ctx->state[1] = 0xEFCDAB89;
    ctx->state[2] = 0x98BADCFE;
    ctx->state[3] = 0x10325476;
    ctx->state[4] = 0xC3D2E1F0;
    ctx->count[0] = ctx->count[1] = 0;
}

void SHA1Update(SHA1_CTX *ctx, const uint8_t *data, uint32_t len) {
    uint32_t i, j = (ctx->count[0] >> 3) & 63;
    if ((ctx->count[0] += len << 3) < (len << 3)) ctx->count[1]++;
    ctx->count[1] += (len >> 29);
    uint32_t partLen = 64 - j;
    uint32_t index = 0;
    if (len >= partLen) {
        memcpy(&ctx->buffer[j], &data[0], partLen);
        SHA1Transform(ctx->state, ctx->buffer);
        for (i = partLen; i + 63 < len; i += 64)
            SHA1Transform(ctx->state, &data[i]);
        j = 0; index = i;
    }
    memcpy(&ctx->buffer[j], &data[index], len - index);
}

void SHA1Final(uint8_t digest[20], SHA1_CTX *ctx) {
    uint8_t finalcount[8];
    for (int i = 0; i < 8; ++i)
        finalcount[i] = static_cast<uint8_t>((ctx->count[(i >= 4 ? 0 : 1)] >> ((3-(i & 3)) * 8)) & 255);
    SHA1Update(ctx, (uint8_t*)"\200", 1);
    while ((ctx->count[0] & 504) != 448)
        SHA1Update(ctx, (uint8_t*)"\0", 1);
    SHA1Update(ctx, finalcount, 8);
    for (int i = 0; i < 20; ++i)
        digest[i] = static_cast<uint8_t>((ctx->state[i>>2] >> ((3 - (i & 3)) * 8)) & 255);
    memset(ctx, 0, sizeof(*ctx));
}

void SHA1(const std::string& input, unsigned char output[20]) {
    SHA1_CTX ctx;
    SHA1Init(&ctx);
    SHA1Update(&ctx, reinterpret_cast<const uint8_t*>(input.c_str()), input.length());
    SHA1Final(output, &ctx);
}

std::string generateAcceptKey(const std::string& clientKey) {
    std::string GUID = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    std::string fullKey = clientKey + GUID;
    unsigned char hash[20];
    SHA1(fullKey, hash);
    return base64Encode(hash, 20);
}

void handleClient(int clientSocket) {
    char buffer[4096];
    int received = recv(clientSocket, buffer, sizeof(buffer) - 1, 0);
    if (received <= 0) return;
    buffer[received] = 0;
    std::string request(buffer);

    size_t keyStart = request.find("Sec-WebSocket-Key: ");
    if (keyStart == std::string::npos) return;
    keyStart += 19;
    size_t keyEnd = request.find("\r\n", keyStart);
    std::string clientKey = request.substr(keyStart, keyEnd - keyStart);

    std::string acceptKey = generateAcceptKey(clientKey);
    std::stringstream response;
    response << "HTTP/1.1 101 Switching Protocols\r\n"
             << "Upgrade: websocket\r\n"
             << "Connection: Upgrade\r\n"
             << "Sec-WebSocket-Accept: " << acceptKey << "\r\n\r\n";
    send(clientSocket, response.str().c_str(), response.str().size(), 0);
    std::cout << "[+] Client connected.\n";

    while (running) {
        char recvBuf[4096];
        int len = recv(clientSocket, recvBuf, sizeof(recvBuf), 0);
        if (len <= 0) break;
        unsigned char opcode = recvBuf[0] & 0x0F;
        if (opcode == 0x8) break;
        unsigned char payloadLen = recvBuf[1] & 0x7F;
        int maskStart = 2;
        if (payloadLen == 126) maskStart = 4;
        else if (payloadLen == 127) maskStart = 10;
        unsigned char* maskKey = (unsigned char*)&recvBuf[maskStart];
        int dataStart = maskStart + 4;
        int dataLen = len - dataStart;
        std::string decoded;
        for (int i = 0; i < dataLen; ++i)
            decoded += recvBuf[dataStart + i] ^ maskKey[i % 4];
        std::cout << "Received: " << decoded << std::endl;
        std::string frame;
        frame += 0x81;
        frame += static_cast<char>(decoded.size());
        frame += decoded;
        send(clientSocket, frame.c_str(), frame.size(), 0);
    }

#ifdef _WIN32
    closesocket(clientSocket);
#else
    close(clientSocket);
#endif
    std::cout << "[-] Client disconnected.\n";
}

int main(int argc, char* argv[]) {
    signal(SIGINT, handle_sigint);
    gst_init(&argc, &argv);

    std::string pipeline_desc;
#ifdef _WIN32
    pipeline_desc =
        "videotestsrc pattern=ball ! "
        "videoconvert ! "
        "videoscale ! "
        "video/x-raw,width=640,height=480 ! "
        "autovideosink";
#else
    pipeline_desc =
        "v4l2src device=/dev/video0 ! "
        "videoconvert ! "
        "videoscale ! "
        "video/x-raw,width=640,height=480 ! "
        "xvimagesink";
#endif

    GstElement* pipeline = gst_parse_launch(pipeline_desc.c_str(), nullptr);
    gst_element_set_state(pipeline, GST_STATE_PLAYING);

#ifdef _WIN32
    WSADATA wsaData;
    WSAStartup(MAKEWORD(2, 2), &wsaData);
#endif

    int serverSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (serverSocket < 0) return 1;
    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(PORT);
    serverAddr.sin_addr.s_addr = INADDR_ANY;
    if (bind(serverSocket, (sockaddr*)&serverAddr, sizeof(serverAddr)) < 0) return 1;
    if (listen(serverSocket, 10) < 0) return 1;
    std::cout << "WebSocket server listening on port " << PORT << "\n";

    while (running) {
        sockaddr_in clientAddr{};
        socklen_t addrLen = sizeof(clientAddr);
        int clientSocket = accept(serverSocket, (sockaddr*)&clientAddr, &addrLen);
        if (clientSocket < 0) continue;
        std::thread clientThread(handleClient, clientSocket);
        clientThread.detach();
    }

#ifdef _WIN32
    closesocket(serverSocket);
    WSACleanup();
#else
    close(serverSocket);
#endif

    gst_element_set_state(pipeline, GST_STATE_NULL);
    gst_object_unref(pipeline);
    std::cout << "Server shut down.\n";
    return 0;
}
