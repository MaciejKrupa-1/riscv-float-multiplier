# Moduł jądra Linux z interfejsem PROCFS — mnożenie zmiennoprzecinkowe 64-bit

Projekt realizowany w ramach przedmiotu **Systemy Komputerowe (SYKOM)** na Politechnice Warszawskiej (WEiTI).

## Opis

Projekt obejmuje trzy współpracujące moduły:

1. **Moduł Verilog (`gpioemu.v`)** — peryferium sprzętowe zintegrowane z emulowanym 32-bitowym SoC. Realizuje mnożenie dwóch 64-bitowych liczb zmiennoprzecinkowych zapisanych w niestandardowym formacie. Zaimplementowane jako automat stanów — bez pętli, bez zewnętrznych bibliotek.

2. **Moduł jądra Linux (`kernel_module.c`)** — sterownik komunikujący się z peryferium przez PROCFS. Udostępnia użytkownikowi pliki do przekazywania argumentów, wyzwalania obliczeń i odczytu wyników.

3. **Aplikacja testowa (`main.c`)** — program w języku C testujący poprawność działania całego systemu, w tym przypadki brzegowe i dokładność reprezentacji zmiennoprzecinkowej.

## Format liczb zmiennoprzecinkowych
Projekt używa niestandardowego 64-bitowego formatu:

|    Pole     | Bity     | Rozmiar  |
|-------------|----------|----------|
| Mantysa     |  [45:0]  | 46 bitów |
| Znak        |  [46]    | 1 bit    |
| Eksponenta  |  [63:47] | 17 bitów |

## Interfejs PROCFS

Po załadowaniu modułu jądra (`modprobe kernel_module`) dostępne są pliki w `/proc/sykom/`:

| Plik     | Tryb       | Opis                                              |
|----------|------------|---------------------------------------------------|
| `a1krma` | zapis      | Argument 1 w formacie dziesiętnym naukowym (np. `3.14e4`) |
| `a2krma` | zapis      | Argument 2 w formacie dziesiętnym naukowym        |
| `ctkrma` | zapis      | Wyzwolenie obliczeń (trigger)                     |
| `rekrma` | odczyt     | Wynik mnożenia w formacie dziesiętnym naukowym    |
| `stkrma` | odczyt     | Status ostatniej operacji                         |

## Mapa rejestrów SoC

| Rejestr         | Adres relatywny | Kierunek |
|-----------------|-----------------|----------|
| ARG1 (młodsza)  | `0x1B0`         | zapis    |
| ARG1 (starsza)  | `0x1B8`         | zapis    |
| ARG2 (młodsza)  | `0x1C0`         | zapis    |
| ARG2 (starsza)  | `0x1C8`         | zapis    |
| STATUS          | `0x1D0`         | odczyt   |
| WYNIK (młodsza) | `0x1D8`         | odczyt   |
| WYNIK (starsza) | `0x1E0`         | odczyt   |
| CTRL            | `0x1E8`         | zapis    |

## Środowisko uruchomieniowe

Projekt działa wyłącznie w emulowanym środowisku:

- **Emulator:** spersonalizowany `qemu-system-riscv32-sykt` (QEMU z własnym SoC)
- **Architektura:** RISC-V RV32I
- **System operacyjny:** Linux zbudowany przez Buildroot
- **Narzędzia:** `makeQemuGpioEmu`, `make_busybox_kernel_module`, `make_busybox_compile`

## Struktura repozytorium

```
 riscv-float-multiplier/
    ├── gpioemu_tb.v
    ├── gpioemu.v
    ├── kernel_module
    │   ├── Config.in
    │   ├── kernel_module.mk
    │   ├── src
    │   │   ├── kernel_module.c
    │   │   └── Makefile
    │   └── testy.py
    ├── main.c
    └── README.md


```

## Użyte technologie

- Verilog (automat stanów, bez zewnętrznych bibliotek)
- C (programowanie jądra Linux, aplikacja testowa)
- Linux Kernel API (PROCFS, `ioremap`, `readl`/`writel`)
- QEMU, RISC-V, Buildroot
