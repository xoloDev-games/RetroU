/*
 * netplay_multi_transport_test.cpp - loopback 1 host + 5 guests.
 */
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>
#include <vector>
#include "netplay_multi_transport.hpp"

using namespace retrou::netplay_multi;

static void sleep_ms(int ms)
{
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

int main()
{
    MultiTransport host;
    if (!host.startHost(0)) {
        fprintf(stderr, "startHost fallo\n");
        return 1;
    }
    const int port = host.boundPort();
    std::atomic<int> guestOk{0};
    std::vector<std::thread> threads;
    for (int g = 1; g <= 5; ++g) {
        threads.emplace_back([&, g]() {
            MultiTransport guest;
            if (!guest.startGuest("127.0.0.1", port)) return;
            const char msg[8] = {'G', 'U', 'E', 'S', 'T', char('0' + g), 0, 0};
            bool sent = false;
            bool got = false;
            for (int i = 0; i < 300 && !(sent && got); ++i) {
                guest.update();
                if (!sent && guest.guestConnected()) {
                    sent = guest.sendTo(0, msg, sizeof(msg));
                }
                Message m;
                if (guest.popMessage(&m)) {
                    if (m.peerId == 0 && m.payload.size() == 5 &&
                        memcmp(m.payload.data(), "HOST!", 5) == 0) {
                        got = true;
                    }
                }
                sleep_ms(2);
            }
            guest.update();
            if (sent && got) guestOk.fetch_add(1);
            guest.stop();
        });
    }
    int received = 0;
    bool broadcastDone = false;
    for (int i = 0; i < 600; ++i) {
        host.update();
        Message m;
        while (host.popMessage(&m)) {
            if (m.payload.size() == 8 && m.payload[0] == 'G') ++received;
        }
        if (!broadcastDone && received == 5 && host.connectedGuests() == 5) {
            const char reply[5] = {'H', 'O', 'S', 'T', '!'};
            host.broadcast(reply, sizeof(reply));
            broadcastDone = true;
        }
        if (broadcastDone && guestOk.load() == 5) break;
        sleep_ms(2);
    }
    for (auto &t : threads) t.join();
    host.stop();
    if (received != 5 || guestOk.load() != 5) {
        fprintf(stderr, "host recibio %d/5, guests ok %d/5\n",
                received, guestOk.load());
        return 1;
    }
    printf("netplay_multi_transport_test: 1 host + 5 guests OK\n");
    return 0;
}
