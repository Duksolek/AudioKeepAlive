# AudioKeepAlive

**AudioKeepAlive** to lekka aplikacja w języku C++20 dla systemów Linux korzystających z PipeWire, której zadaniem jest utrzymywanie stale aktywnego strumienia audio kierowanego bezpośrednio do **EasyEffects**.

---

## 1. Rozwiązywany problem

Podczas korzystania z systemu Fedora Linux (m.in. ze środowiskiem KDE Plasma) i aplikacji **EasyEffects** występuje problem polegający na tym, że po zniknięciu wszystkich aktywnych źródeł dźwięku w PipeWire EasyEffects ulega awarii lub przechodzi w stan uśpienia, powodując problemy z przywracaniem przetwarzania audio.

**AudioKeepAlive** działa w tle jako lekkie, niezależne obejście tego problemu — bez GUI, konfiguratora i zbędnych zależności.

---

## 2. Jak to działa

Aplikacja korzysta bezpośrednio z natywnego API PipeWire (`libpipewire-0.3`) bez dodatkowych warstw pośrednich (takich jak SDL czy PortAudio).

### Kluczowe mechanizmy zaimplementowane w kodzie

1. **Stały strumień kierowany do EasyEffects**
   - Tworzy klienta PipeWire o nazwie `AudioKeepAlive` (`Audio` / `Playback` / `Music`) z parametrami **F32, 48 000 Hz, stereo (2 kanały)**.
   - Ustawia właściwości strumienia `node.target = easyeffects_sink` oraz `node.dont-reconnect = false`, kierując dźwięk bezpośrednio na wejście EasyEffects i pozwalając na automatyczne ponowne spięcie po restarcie EasyEffects.
   - Przetwarzanie odbywa się w wątku czasu rzeczywistego (`PW_STREAM_FLAG_RT_PROCESS`) ze zmapowanymi buforami (`PW_STREAM_FLAG_MAP_BUFFERS`) i automatycznym łączeniem (`PW_STREAM_FLAG_AUTOCONNECT`).

2. **Niesłyszalny mikro-szum (~`-100 dB`) zamiast czystych zer**
   - Zamiast wysyłać absolutną cyfrową ciszę (`0.0f`), callback `on_stream_process` generuje bardzo szybkim generatorem pseudolosowym LCG (Linear Congruential Generator) mikro-szum przeskalowany mnożnikiem `0.00001f` (poziom ok. **-100 dB**).
   - Sygnał ten jest całkowicie niesłyszalny podczas normalnego użytkowania komputera, a jednocześnie zapobiega aktywowaniu mechanizmów detekcji ciszy i usypianiu EasyEffects.

3. **Automatyczne odzyskiwanie połączenia**
   - Callback `on_stream_state_changed` monitoruje stan strumienia.
   - W przypadku wystąpienia błędu (`PW_STREAM_STATE_ERROR`) lub nieoczekiwanego rozłączenia (`PW_STREAM_STATE_STREAMING` -> `PW_STREAM_STATE_UNCONNECTED`) pętla główna niszczy stary strumień, odczekuje **2 sekundy** i ponawia próbę połączenia aż do skutku.

4. **Logowanie zdarzeń (plik + `journald`)**
   - Moduł `Logger` zapisuje zdarzenia jednocześnie na standardowe wyjście (`stdout`, przechwytywane przez `systemd` / `journald`) oraz dopisuje je do pliku:
     ```text
     ~/.local/share/AudioKeepAlive/log.txt
     ```
   - Przykładowy format logów:
     ```text
     [2026-07-09 22:00:01] PipeWire initialized
     [2026-07-09 22:00:01] Stream created
     [2026-07-09 22:00:01] Stream connected
     [2026-07-09 22:00:01] Program started
     [2026-07-09 22:15:32] Stream unexpectedly disconnected
     [2026-07-09 22:15:32] PipeWire disconnected or error occurred
     [2026-07-09 22:15:32] Stream destroyed
     [2026-07-09 22:15:32] Waiting 2 seconds before reconnecting...
     [2026-07-09 22:15:34] Attempting reconnect...
     [2026-07-09 22:15:34] Stream created
     [2026-07-09 22:15:34] Stream connected
     [2026-07-09 22:15:34] Stream restored
     ```

5. **Bezpieczne zamykanie**
   - Obsługa sygnałów `SIGINT` oraz `SIGTERM` przerywa pętlę główną, zamyka strumień, niszczy `pw_main_loop` i wywołuje `pw_deinit()`.

---

## 3. Technologia

| Element | Technologia |
| --- | --- |
| Język | C++20 |
| System docelowy | Fedora Linux (KDE Plasma) |
| Serwer audio | PipeWire |
| API audio | `libpipewire-0.3` (wykrywane przez `PkgConfig`) |
| Format audio | `SPA_AUDIO_FORMAT_F32` (32-bit float) |
| Częstotliwość próbkowania | 48 000 Hz |
| Kanały | 2 (Stereo) |
| System budowania | CMake (>= 3.20) |
| Autostart | `systemd --user` |

---

## 4. Struktura projektu

```text
AudioKeepAlive/
├── src/
│   ├── main.cpp         # Punkt wejścia, rejestracja sygnałów SIGINT/SIGTERM, uruchomienie aplikacji
│   ├── KeepAlive.h      # Definicja klasy zarządzającej cyklem życia strumienia PipeWire
│   ├── KeepAlive.cpp    # Obsługa PipeWire, generator mikro-szumu (-100 dB), mechanizm reconnect
│   ├── Logger.h         # Definicja wielowątkowego singletona logującego
│   ├── Logger.cpp       # Zapis logów na stdout oraz do ~/.local/share/AudioKeepAlive/log.txt
│   └── audio-src.c      # Historyczny przykład z dokumentacji PipeWire (referencyjny, niekompilowany)
├── CMakeLists.txt       # Konfiguracja budowania projektu
├── instruction          # Skrócona ściągawka z komendami systemd i diagnostyki
└── README.md            # Dokumentacja projektu
```

---

## 5. Wymagania i budowanie

### Zależności (Fedora Linux)

```bash
sudo dnf install cmake gcc-c++ pkgconf-pkg-config pipewire-devel
```

### Kompilacja

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Po zbudowaniu plik wykonywalny znajduje się w `build/AudioKeepAlive`.

---

## 6. Instalacja i autostart (`systemd --user`)

### 1. Skopiowanie pliku wykonywalnego

```bash
mkdir -p ~/.local/bin
cp build/AudioKeepAlive ~/.local/bin/AudioKeepAlive
```

*(Jeśli budujesz projekt w CLion, binarka znajduje się zwykle w `cmake-build-debug/AudioKeepAlive` lub `cmake-build-release/AudioKeepAlive`.)*

### 2. Utworzenie pliku usługi systemd

Utwórz plik `~/.config/systemd/user/audiokeepalive.service`:

```ini
[Unit]
Description=AudioKeepAlive - PipeWire stream keep-alive for EasyEffects
After=pipewire.service pipewire-pulse.service wireplumber.service
Wants=pipewire.service

[Service]
ExecStart=%h/.local/bin/AudioKeepAlive
Restart=on-failure
RestartSec=3

[Install]
WantedBy=default.target
```

### 3. Włączenie i uruchomienie usługi

Wszystkie komendy wykonuj jako zwykły użytkownik (**bez `sudo`**):

```bash
systemctl --user daemon-reload
systemctl --user enable --now audiokeepalive.service
```

---

## 7. Zarządzanie usługą i diagnostyka

### Zarządzanie usługą

```bash
# Status usługi
systemctl --user status audiokeepalive.service

# Uruchomienie / zatrzymanie / restart
systemctl --user start audiokeepalive.service
systemctl --user stop audiokeepalive.service
systemctl --user restart audiokeepalive.service

# Wyłączenie autostartu
systemctl --user disable audiokeepalive.service

# Przeładowanie konfiguracji po edycji pliku .service
systemctl --user daemon-reload
```

### Podgląd logów i połączeń PipeWire

```bash
# Podgląd logów na żywo z journald
journalctl --user -u audiokeepalive.service -f

# Podgląd pliku logów aplikacji
cat ~/.local/share/AudioKeepAlive/log.txt

# Weryfikacja aktywnych połączeń w PipeWire (powinno być widać AudioKeepAlive -> EasyEffects)
pw-link -I -l
```

### Aktualizacja po zmianach w kodzie

```bash
cmake --build build
cp build/AudioKeepAlive ~/.local/bin/AudioKeepAlive
systemctl --user restart audiokeepalive.service
```

### Opcjonalna konfiguracja WirePlumber

Jako uzupełnienie działania aplikacji można zastosować regułę WirePlumber blokującą usypianie węzła EasyEffects, umieszczoną w:

```text
~/.config/wireplumber/wireplumber.conf.d/99-stop-easyeffects-suspension.conf
```
