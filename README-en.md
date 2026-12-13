# DDR & GDDR — Data Duplicator Runner

Console (**DDR**) and graphical (**GDDR**, Qt6) C++17 utilities for Linux that build the `dd` command, unmount target drive partitions, protect system drives, run `sync` after writing, and ask for double confirmation before wiping data.

## About the Name

The first two letters **DD** nod to the classic `dd` utility, while deliberately shifting its expansion: classic `dd` stands for **Data Definition**, whereas here it stands for **Data Duplicator** (*Data Duplicator Runner* and *Graphical Data Duplicator Runner*) — purely for the fun of it.

## Languages

Three languages are supported: `ru`, `en`, and `es`[cite: 1].
* In **DDR**, you can pick the language on startup or pass `--lang ru|en|es`[cite: 1].
* In **GDDR**, you can switch the language right in the window[cite: 1].

## Building from the Command Line

### Graphical version (`gddr`, Qt6 + CMake)

```bash
cd gddr
cmake -S . -B build
cmake --build build -j
./build/gddr
```

### Console version (ddr, C++17 + CMake)
```bash
cd ddr
cmake -S . -B build
cmake --build build -j
sudo ./build/ddr --lang en
```
