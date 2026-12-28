# Firmware-Tests

Host-basierte Tests für die pure-C-Parser und die Linux-Plattformdienste der
Firmware. Keine ESP-IDF-Toolchain, keine QEMU-Emulation. `make test` führt alle
Tests aus und besteht aus zwei Teilen: `make test-host` braucht nur `gcc` (mit
pthreads), `make test-linux` zusätzlich einige Entwicklungspakete (siehe unten).
Fehlen sie, bricht `make test` mit einem Hinweis ab.

Die JSON-Tests ziehen `cJSON` aus
`$(IDF_PATH)/components/json/cJSON/` (nur die `.c`-/`.h`-Dateien, keine
Toolchain-Aktivierung). Default `IDF_PATH=$(HOME)/tools/esp/esp-idf`, bei
abweichendem Pfad: `make test IDF_PATH=/...`.

`test_storage_sim` lässt das Speicher-Budget (`../main/storage.c`) gegen den
LittleFS-Kern laufen, den die Firmware linkt: die Quellen der Komponente
`joltwallet/littlefs` unter `../managed_components/`. Die holt der
Component-Manager bei jedem `idf.py build` oder `idf.py reconfigure`; in einem
frischen Checkout also einmal `idf.py reconfigure` im Firmware-Verzeichnis,
sonst bricht `make test` mit genau diesem Hinweis ab.

## Ausführen

```bash
cd phoneblock-dongle/firmware/test
make -j8 test
```

Bei Fehlschlägen erscheint pro betroffenem Testfall eine Zeile mit
Funktionsname, Input, erwartetem Wert und tatsächlichem Wert.

## Linux-Build der Firmwaremodule (`make test-linux`)

Die portablen Firmwaremodule lassen sich auch für Linux bauen; die
Plattformschicht ist geteilt (`../core/platform_linux.c`: libc und pthreads,
läuft in `make test-host` mit; `../core/platform_linux_net.c`: libcurl und OpenSSL,
nur in `make test-linux`). Nötig sind die Build-Abhängigkeiten aus
`../../debian/control` (`Build-Depends`).

```bash
make test-linux
```

Das kompiliert die Module mit `-Werror` zu
`../build/linux-host/libphoneblock_firmware_linux.a` (einzeln: `make
linux-firmware`), baut den Dienst `../build/linux-host/phoneblock-dongle` (`make
phoneblock_linux`, Einstiegspunkt `../main/main_linux.c`) und führt die
Linux-Tests aus (`LINUX_BINS` und die Shell-Tests im Target `test-linux` des
Makefiles). Der Build des Dienstes selbst steht in `../linux/Makefile`, den
dieses Makefile einbindet und den auch `debian/rules` nutzt; `make -C ../linux`
baut ihn ohne Tests. Paket und Betrieb des Dienstes: `../../debian/README.md`.

## Neue Tests hinzufügen

Ein neuer Testfall ist genau eine Zeile in der passenden `test_*`-Funktion.
Erster Parameter ist der **erwartete Wert**, zweiter der **Input**:

```c
expect_parse_uri("sip:alice@example.com",
                 "\"Alice\" <sip:alice@example.com>;tag=xyz");

expect_normalize_de("017412345678", "+4917412345678");

expect_dialable(false, "**622");
```

Wer einen komplett neuen Parser abdecken will, ergänzt

1. Den Prototyp in `../main/sip_parse.h` (beziehungsweise im jeweiligen
    Modulverzeichnis unter `../core/`)
2. Die Implementation in `../main/sip_parse.c`
3. Einen Wrapper `expect_<fn>(...)` in `test_sip_parse.c`
4. Eine `test_<fn>(void)`-Funktion mit den gewünschten Assertions
5. Einen Aufruf dieser Testfunktion in `main()`

## Warum separat vom ESP-IDF-Build?

Der Test-Runner soll auf jedem Entwickler-Rechner mit einem Standard-`gcc`
laufen, ohne ESP-IDF zu aktivieren. Deshalb enthält `sip_parse.c` bewusst
nur `<string.h>` / `<strings.h>`-Abhängigkeiten — keine `esp_*`-, `lwip`-
oder `mbedtls`-Headers.

Für Integrationstests mit Socket-Code ist eine QEMU-basierte Runde das
geeignete Mittel (siehe `firmware/README.md`).
