//
// Created by david on 9.07.2026.
//

#ifndef AUDIOKEEPALIVE_KEEPALIVE_H
#define AUDIOKEEPALIVE_KEEPALIVE_H
#pragma once
#include <pipewire/pipewire.h>
#include <spa/param/audio/format-utils.h>
#include <atomic>

class KeepAlive {
public:
    KeepAlive();
    ~KeepAlive();

    bool init();
    void run();
    void stop();
    void triggerReconnect();

private:
    bool createStream();
    void destroyStream();
    void handleReconnect();

    // Callbacks dla PipeWire
    static void on_stream_process(void *userdata);
    static void on_stream_state_changed(void *userdata, enum pw_stream_state old_state, enum pw_stream_state state, const char *error);

    struct pw_main_loop* loop = nullptr;
    struct pw_stream* stream = nullptr;

    std::atomic<bool> running{false};
    std::atomic<bool> reconnectNeeded{false};

    static inline const struct pw_stream_events stream_events = {
        .version = PW_VERSION_STREAM_EVENTS,
        .state_changed = on_stream_state_changed,
        .process = on_stream_process,
    };
};


#endif //AUDIOKEEPALIVE_KEEPALIVE_H
