# DDR & GDDR — Data Duplicator Runner

Консольная (**DDR**) и графическая (**GDDR**, Qt6) утилиты на C++17 для Linux, которые собирают команду `dd`, отмонтируют разделы целевого диска, защищают системные накопители, выполняют `sync` после записи и просят двойное подтверждение перед уничтожением данных.

## О названии

Первые две буквы **DD** отсылают к классической утилите `dd`, но в расшифровках заложен осознанный сдвиг: у оригинальной `dd` это **Data Definition**, а у нашего проекта — **Data Duplicator** (*Data Duplicator Runner* и *Graphical Data Duplicator Runner*). Причина простая — по приколу.

## Языки

Поддерживаются три языка: `ru`, `en` и `es`.
* В **DDR** язык можно выбрать при запуске или передать флагом `--lang ru|en|es`.
* В **GDDR** язык переключается прямо в окне.

## Сборка из консоли

### Графическая версия (`gddr`, Qt6 + CMake)

```bash
cd gddr
cmake -S . -B build
cmake --build build -j
./build/gddr
```
### Консольная версия (ddr, C++17 + CMake)

```bash
cd ddr
cmake -S . -B build
cmake --build build -j
sudo ./build/ddr --lang ru
```
