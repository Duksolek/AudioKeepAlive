#include "KeepAlive.h"
#include "Logger.h"
#include <cstring>
#include <thread>
#include <chrono>
#include <spa/utils/result.h> // <--- POTRZEBNE DLA spa_strerror

constexpr uint32_t SAMPLE_RATE = 48000;
constexpr uint32_t CHANNELS = 2;

KeepAlive::KeepAlive() {
    pw_init(nullptr, nullptr);
    Logger::getInstance().log("PipeWire initialized");
}

KeepAlive::~KeepAlive() {
    destroyStream();
    if (loop) {
        pw_main_loop_destroy(loop);
    }
    pw_deinit();
    Logger::getInstance().log("Program finished");
}

bool KeepAlive::init() {
    loop = pw_main_loop_new(nullptr);
    if (!loop) {
        Logger::getInstance().log("Failed to create PipeWire main loop");
        return false;
    }

    return createStream();
}

bool KeepAlive::createStream() {
    uint8_t buffer[1024];
    struct spa_pod_builder b = SPA_POD_BUILDER_INIT(buffer, sizeof(buffer));
    const struct spa_pod *params[1];
    uint32_t n_params = 0;

    struct pw_properties *props = pw_properties_new(
        PW_KEY_MEDIA_TYPE, "Audio",
        PW_KEY_MEDIA_CATEGORY, "Playback",
        PW_KEY_MEDIA_ROLE, "Music",

        // Zmuszamy PipeWire, by połączył nas bezpośrednio z EasyEffects
        "node.target", "easyeffects_sink",
        "node.dont-reconnect", "false", // Pozwól na ponowne połączenie, jeśli EE wstanie na nowo
        NULL
    );

    stream = pw_stream_new_simple(
        pw_main_loop_get_loop(loop),
        "AudioKeepAlive",
        props,
        &stream_events,
        this
    );

    if (!stream) {
        Logger::getInstance().log("Failed to create stream");
        return false;
    }
    Logger::getInstance().log("Stream created");

    struct spa_audio_info_raw audio_info = {
        .format = SPA_AUDIO_FORMAT_F32,
        .flags = 0,
        .rate = SAMPLE_RATE,
        .channels = CHANNELS,
        .position = {0}
    };

    params[n_params++] = spa_format_audio_raw_build(&b, SPA_PARAM_EnumFormat, &audio_info);

    int res = pw_stream_connect(
        stream,
        PW_DIRECTION_OUTPUT,
        PW_ID_ANY,
        static_cast<enum pw_stream_flags>(
            PW_STREAM_FLAG_AUTOCONNECT |
            PW_STREAM_FLAG_MAP_BUFFERS |
            PW_STREAM_FLAG_RT_PROCESS
        ),
        params, n_params
    );

    if (res < 0) {
        Logger::getInstance().log("Failed to connect stream: " + std::string(spa_strerror(res)));
        return false;
    }

    Logger::getInstance().log("Stream connected");
    return true;
}

void KeepAlive::destroyStream() {
    if (stream) {
        pw_stream_destroy(stream);
        stream = nullptr;
        Logger::getInstance().log("Stream destroyed");
    }
}

void KeepAlive::run() {
    running = true;
    Logger::getInstance().log("Program started");

    // Pobieramy natywną pętlę PipeWire, która obsługuje iterację
    struct pw_loop* native_loop = pw_main_loop_get_loop(loop);

    while (running) {
        // Poprawione wywołanie: pw_loop_iterate zamiast pw_main_loop_iterate
        // Przetwarza zdarzenia przez maksymalnie 100ms lub do pierwszego zdarzenia
        pw_loop_iterate(native_loop, 100);

        if (reconnectNeeded) {
            handleReconnect();
        }
    }
}

void KeepAlive::stop() {
    running = false;
    if (loop) {
        pw_main_loop_quit(loop);
    }
}

void KeepAlive::triggerReconnect() {
    reconnectNeeded = true;
}

void KeepAlive::handleReconnect() {
    reconnectNeeded = false;
    Logger::getInstance().log("PipeWire disconnected or error occurred");

    destroyStream();

    Logger::getInstance().log("Waiting 2 seconds before reconnecting...");
    std::this_thread::sleep_for(std::chrono::seconds(2));

    Logger::getInstance().log("Attempting reconnect...");
    if (createStream()) {
        Logger::getInstance().log("Stream restored");
    } else {
        reconnectNeeded = true;
    }
}

void KeepAlive::on_stream_process(void *userdata) {
    auto* self = static_cast<KeepAlive*>(userdata);
    struct pw_buffer *b = pw_stream_dequeue_buffer(self->stream);
    if (!b) return;

    struct spa_buffer *buf = b->buffer;
    float *dst = static_cast<float*>(buf->datas[0].data);
    if (!dst) return;

    int stride = sizeof(float) * CHANNELS;
    int n_frames = buf->datas[0].maxsize / stride;
    if (b->requested) {
        n_frames = SPA_MIN((int)b->requested, n_frames);
    }

    // Generator mikro-szumu zapobiegający przechodzeniu EasyEffects w stan uśpienia
    // Używamy statycznej zmiennej, aby zachować stan między wywołaniami (szybki generator LCG)
    static uint32_t seed = 123456789;

    for (int i = 0; i < n_frames; i++) {
        // Bardzo szybkie generowanie liczby pseudolosowej (Linear Congruential Generator)
        seed = seed * 1664525 + 1013904223;

        // Przekształcenie na zakres typu float [-1.0, 1.0]
        float raw_noise = (float)seed / (float)0xFFFFFFFF; // Zakres 0.0 do 1.0
        raw_noise = (raw_noise * 2.0f) - 1.0f;             // Zakres -1.0 do 1.0

        // Skalowanie do poziomu skrajnie niesłyszalnego (ok. -100 dB),
        // ale wystarczającego, by oszukać algorytmy detekcji ciszy
        float micro_noise = raw_noise * 0.00001f;

        for (uint32_t c = 0; c < CHANNELS; c++) {
            *dst++ = micro_noise;
        }
    }

    buf->datas[0].chunk->offset = 0;
    buf->datas[0].chunk->stride = stride;
    buf->datas[0].chunk->size = n_frames * stride;

    pw_stream_queue_buffer(self->stream, b);
}

void KeepAlive::on_stream_state_changed(void *userdata, enum pw_stream_state old_state, enum pw_stream_state state, const char *error) {
    auto* self = static_cast<KeepAlive*>(userdata);
    if (state == PW_STREAM_STATE_ERROR) {
        Logger::getInstance().log("Stream error: " + std::string(error ? error : "unknown"));
        self->triggerReconnect();
    } else if (state == PW_STREAM_STATE_UNCONNECTED && old_state == PW_STREAM_STATE_STREAMING) {
        Logger::getInstance().log("Stream unexpectedly disconnected");
        self->triggerReconnect();
    }
}