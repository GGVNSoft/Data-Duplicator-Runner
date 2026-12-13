#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

namespace fs = std::filesystem;

enum class Lang { Ru, En, Es };

static std::string tr(Lang lang, const char* ru, const char* en, const char* es) {
    switch (lang) {
    case Lang::En: return en;
    case Lang::Es: return es;
    case Lang::Ru:
    default:       return ru;
    }
}

static Lang parseLang(const std::string& s) {
    if (s == "en" || s == "EN") return Lang::En;
    if (s == "es" || s == "ES") return Lang::Es;
    return Lang::Ru;
}

namespace Color {
const std::string Reset  = "\033[0m";
const std::string Bold   = "\033[1m";
const std::string Red    = "\033[1;31m";
const std::string Green  = "\033[1;32m";
const std::string Yellow = "\033[1;33m";
const std::string Cyan   = "\033[1;36m";
const std::string Gray   = "\033[0;90m";
}

struct BlockDevice {
    std::string name;
    std::string path;
    std::string model;
    uint64_t size_bytes = 0;
    bool removable = false;
    bool is_system = false;
};

static std::string trim(const std::string& str) {
    size_t first = str.find_first_not_of(" \t\n\r");
    if (first == std::string::npos) return "";
    size_t last = str.find_last_not_of(" \t\n\r");
    return str.substr(first, (last - first + 1));
}

static std::string readFileLine(const fs::path& path) {
    std::ifstream file(path);
    std::string line;
    if (file.is_open() && std::getline(file, line)) {
        return trim(line);
    }
    return "";
}

static std::string formatSize(uint64_t bytes) {
    const char* units[] = {"B", "KB", "MB", "GB", "TB"};
    int unit_idx = 0;
    double size = static_cast<double>(bytes);
    while (size >= 1024.0 && unit_idx < 4) {
        size /= 1024.0;
        unit_idx++;
    }
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2) << size << " " << units[unit_idx];
    return oss.str();
}

static bool checkIfSystemDrive(const std::string& dev_name) {
    std::ifstream mounts("/proc/mounts");
    std::string device, mountpoint;
    std::string prefix = "/dev/" + dev_name;

    while (mounts >> device >> mountpoint) {
        std::string dummy;
        std::getline(mounts, dummy);

        if (device.find(prefix) == 0) {
            if (mountpoint == "/" || mountpoint == "/boot" ||
                mountpoint == "/boot/efi" || mountpoint == "/home") {
                return true;
            }
        }
    }
    return false;
}

static std::vector<BlockDevice> scanDevices() {
    std::vector<BlockDevice> devices;
    const fs::path sys_block("/sys/block");
    if (!fs::exists(sys_block)) return devices;

    for (const auto& entry : fs::directory_iterator(sys_block)) {
        std::string name = entry.path().filename().string();

        if (name.find("loop") == 0 || name.find("ram") == 0 ||
            name.find("zram") == 0 || name.find("dm-") == 0) {
            continue;
        }

        std::string size_str = readFileLine(entry.path() / "size");
        if (size_str.empty()) continue;

        uint64_t sectors = 0;
        try {
            sectors = std::stoull(size_str);
        } catch (...) {
            continue;
        }
        if (sectors == 0) continue;

        BlockDevice dev;
        dev.name = name;
        dev.path = "/dev/" + name;
        dev.size_bytes = sectors * 512ULL;
        dev.removable = (readFileLine(entry.path() / "removable") == "1");
        dev.is_system = checkIfSystemDrive(name);

        std::string vendor = readFileLine(entry.path() / "device/vendor");
        std::string model = readFileLine(entry.path() / "device/model");
        std::string full_model = trim(vendor + " " + model);
        dev.model = full_model.empty() ? "Unknown Drive" : full_model;

        devices.push_back(dev);
    }

    std::sort(devices.begin(), devices.end(), [](const BlockDevice& a, const BlockDevice& b) {
        if (a.removable != b.removable) return a.removable > b.removable;
        return a.name < b.name;
    });

    return devices;
}

static void unmountPartitions(Lang lang, const std::string& dev_name) {
    std::ifstream mounts("/proc/mounts");
    std::string device, mountpoint;
    std::string prefix = "/dev/" + dev_name;
    std::vector<std::string> to_unmount;

    while (mounts >> device >> mountpoint) {
        std::string dummy;
        std::getline(mounts, dummy);
        if (device.find(prefix) == 0) {
            to_unmount.push_back(device);
        }
    }

    for (const auto& part : to_unmount) {
        std::cout << Color::Gray
                  << tr(lang, "[*] Отмонтирую ", "[*] Unmounting ", "[*] Desmontando ")
                  << part << "..." << Color::Reset << "\n";
        pid_t pid = fork();
        if (pid == 0) {
            execlp("umount", "umount", part.c_str(), nullptr);
            _exit(1);
        } else if (pid > 0) {
            int status = 0;
            waitpid(pid, &status, 0);
        }
    }
}

static bool askYesNo(Lang lang, const std::string& question, bool default_yes = false) {
    std::cout << question << (default_yes ? " [Y/n]: " : " [y/N]: ");
    std::string answer;
    std::getline(std::cin, answer);
    answer = trim(answer);

    if (answer.empty()) return default_yes;
    return (answer == "y" || answer == "Y" ||
            answer == "д" || answer == "Д" ||
            answer == "s" || answer == "S");
}

int main(int argc, char* argv[]) {
    Lang lang = Lang::Ru;
    bool lang_set_via_cli = false;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--lang" && i + 1 < argc) {
            lang = parseLang(argv[++i]);
            lang_set_via_cli = true;
        } else if (arg.rfind("--lang=", 0) == 0) {
            lang = parseLang(arg.substr(7));
            lang_set_via_cli = true;
        }
    }

    if (!lang_set_via_cli) {
        std::cout << "Language / Язык / Idioma [1: ru, 2: en, 3: es] (default 1): ";
        std::string lang_in;
        std::getline(std::cin, lang_in);
        lang_in = trim(lang_in);
        if (lang_in == "2" || lang_in == "en" || lang_in == "EN") lang = Lang::En;
        else if (lang_in == "3" || lang_in == "es" || lang_in == "ES") lang = Lang::Es;
        else lang = Lang::Ru;
        std::cout << "\n";
    }

    std::cout << Color::Cyan
              << "==============================================\n"
              << tr(lang,
                    "      DDR — Data Duplicator Runner (CLI)      \n",
                    "      DDR — Data Duplicator Runner (CLI)      \n",
                    "      DDR — Data Duplicator Runner (CLI)      \n")
              << "=============================================="
              << Color::Reset << "\n\n";

    if (geteuid() != 0) {
        std::cerr << Color::Red
                  << tr(lang,
                        "[Ошибка] Нужны права root для доступа к блочным устройствам.\nЗапустите так: sudo ./build/ddr",
                        "[Error] Root privileges are required to access block devices.\nRun with: sudo ./build/ddr",
                        "[Error] Se requieren privilegios de root para acceder a dispositivos de bloque.\nEjecuta: sudo ./build/ddr")
                  << Color::Reset << "\n";
        return 1;
    }

    // 1. Выбор образа
    std::string image_path;
    std::cout << Color::Bold
              << tr(lang,
                    "1. Путь к образу (.iso / .img): ",
                    "1. Image path (.iso / .img): ",
                    "1. Ruta de la imagen (.iso / .img): ")
              << Color::Reset;
    std::getline(std::cin, image_path);
    image_path = trim(image_path);

    if (image_path.size() >= 2 &&
        ((image_path.front() == '\'' && image_path.back() == '\'') ||
         (image_path.front() == '"' && image_path.back() == '"'))) {
        image_path = image_path.substr(1, image_path.size() - 2);
    }

    if (!fs::exists(image_path) || !fs::is_regular_file(image_path)) {
        std::cerr << Color::Red
                  << tr(lang, "[Ошибка] Файл не найден: ", "[Error] File not found: ", "[Error] Archivo no encontrado: ")
                  << image_path << Color::Reset << "\n";
        return 1;
    }

    uint64_t img_size = fs::file_size(image_path);
    std::cout << Color::Green << "   OK: " << formatSize(img_size) << Color::Reset << "\n\n";

    // 2. Выбор накопителя
    auto devices = scanDevices();
    if (devices.empty()) {
        std::cerr << Color::Red
                  << tr(lang,
                        "[Ошибка] Накопители не найдены.",
                        "[Error] No storage devices found.",
                        "[Error] No se encontraron dispositivos de almacenamiento.")
                  << Color::Reset << "\n";
        return 1;
    }

    std::cout << Color::Bold
              << tr(lang, "2. Накопители:\n", "2. Storage devices:\n", "2. Dispositivos de almacenamiento:\n")
              << Color::Reset;
    for (size_t i = 0; i < devices.size(); ++i) {
        const auto& d = devices[i];
        std::cout << "   [" << (i + 1) << "] "
                  << Color::Cyan << std::left << std::setw(10) << d.path << Color::Reset
                  << " | " << std::right << std::setw(9) << formatSize(d.size_bytes)
                  << " | " << d.model;

        if (d.is_system) {
            std::cout << Color::Red
                      << tr(lang,
                            " [СИСТЕМНЫЙ — ЗАБЛОКИРОВАНО]",
                            " [SYSTEM DRIVE — LOCKED]",
                            " [SISTEMA — BLOQUEADO]")
                      << Color::Reset;
        } else if (d.removable) {
            std::cout << Color::Green << " [USB]" << Color::Reset;
        }
        std::cout << "\n";
    }

    std::cout << "\n" << tr(lang, "Выберите номер устройства: ", "Select device number: ", "Selecciona el número de dispositivo: ");
    std::string choice_str;
    std::getline(std::cin, choice_str);

    int choice = 0;
    try {
        choice = std::stoi(trim(choice_str));
    } catch (...) {
        std::cerr << Color::Red
                  << tr(lang,
                        "[Ошибка] Введите номер из списка.",
                        "[Error] Enter a number from the list.",
                        "[Error] Introduce un número de la lista.")
                  << Color::Reset << "\n";
        return 1;
    }

    if (choice < 1 || static_cast<size_t>(choice) > devices.size()) {
        std::cerr << Color::Red
                  << tr(lang,
                        "[Ошибка] Неверный номер устройства.",
                        "[Error] Invalid device number.",
                        "[Error] Número de dispositivo no válido.")
                  << Color::Reset << "\n";
        return 1;
    }

    const BlockDevice& target = devices[static_cast<size_t>(choice - 1)];

    if (target.is_system) {
        std::cerr << Color::Red
                  << "\n" << tr(lang, "[БЛОКИРОВКА] ", "[LOCKED] ", "[BLOQUEADO] ")
                  << target.path
                  << tr(lang,
                        " используется системой. Запись запрещена.",
                        " is in use by the system. Writing is blocked.",
                        " está en uso por el sistema. Escritura bloqueada.")
                  << Color::Reset << "\n";
        return 1;
    }

    if (img_size > target.size_bytes) {
        std::cerr << Color::Red
                  << "\n" << tr(lang, "[Ошибка] Образ (", "[Error] Image (", "[Error] La imagen (")
                  << formatSize(img_size)
                  << tr(lang, ") не поместится на ", ") does not fit on ", ") no cabe en ")
                  << target.path << " (" << formatSize(target.size_bytes) << ")."
                  << Color::Reset << "\n";
        return 1;
    }

    // 3. Настройки записи
    std::cout << "\n" << Color::Bold
              << tr(lang, "3. Настройки dd:\n", "3. dd options:\n", "3. Opciones de dd:\n")
              << Color::Reset;
    std::cout << tr(lang,
                    "   Размер блока bs [по умолчанию 4M]: ",
                    "   Block size bs [default 4M]: ",
                    "   Tamaño de bloque bs [por defecto 4M]: ");
    std::string bs;
    std::getline(std::cin, bs);
    bs = trim(bs);
    if (bs.empty()) bs = "4M";

    bool use_fsync = askYesNo(
        lang,
        tr(lang,
           "   Добавлять conv=fsync (сброс кэша)?",
           "   Add conv=fsync (flush cache)?",
           "   ¿Añadir conv=fsync (vaciar caché)?"),
        true
        );
    bool use_direct = askYesNo(
        lang,
        tr(lang,
           "   Добавлять oflag=direct (прямая запись без кэша)?",
           "   Add oflag=direct (direct I/O)?",
           "   ¿Añadir oflag=direct (escritura directa)?"),
        false
        );

    std::string arg_if = "if=" + image_path;
    std::string arg_of = "of=" + target.path;
    std::string arg_bs = "bs=" + bs;

    std::string conv_arg = use_fsync ? "conv=fsync" : "";
    std::string oflag_arg = use_direct ? "oflag=direct" : "";

    std::cout << "\n" << Color::Yellow
              << "----------------------------------------------------------\n"
              << tr(lang, "Команда:\n", "Command:\n", "Comando:\n")
              << "  dd " << arg_if << " " << arg_of << " " << arg_bs << " status=progress";
    if (!conv_arg.empty()) std::cout << " " << conv_arg;
    if (!oflag_arg.empty()) std::cout << " " << oflag_arg;
    std::cout << "\n----------------------------------------------------------"
              << Color::Reset << "\n\n";

    // 4. Двойное подтверждение
    std::cout << Color::Red
              << tr(lang,
                    "[ВНИМАНИЕ] Все данные на ",
                    "[WARNING] All data on ",
                    "[ADVERTENCIA] Todos los datos en ")
              << target.path << " (" << target.model << ", " << formatSize(target.size_bytes) << ") "
              << tr(lang,
                    "будут безвозвратно удалены (пока-пока)!\n",
                    "will say bye-bye and be permanently wiped!\n",
                    "dirán adiós y se borrarán permanentemente!\n")
              << Color::Reset;

    if (!askYesNo(
            lang,
            tr(lang,
               "Подтверждаете уничтожение данных на выбранном диске?",
               "Do you confirm wiping all data on the selected drive?",
               "¿Confirmas borrar todos los datos del disco seleccionado?"),
            false)) {
        std::cout << tr(lang, "Отменено.\n", "Cancelled.\n", "Cancelado.\n");
        return 0;
    }

    std::cout << Color::Red
              << tr(lang,
                    "Для старта введите точное имя устройства (",
                    "To start, type the exact device name (",
                    "Para empezar, escribe el nombre exacto del dispositivo (")
              << target.name << "): "
              << Color::Reset;
    std::string typed_name;
    std::getline(std::cin, typed_name);
    if (trim(typed_name) != target.name) {
        std::cout << Color::Yellow
                  << tr(lang,
                        "Имя не совпало. Запись отменена.",
                        "Device name mismatch. Write cancelled.",
                        "El nombre no coincide. Escritura cancelada.")
                  << Color::Reset << "\n";
        return 0;
    }

    // 5. Размонтирование, запись и sync
    std::cout << "\n";
    unmountPartitions(lang, target.name);

    std::vector<const char*> args = {
        "dd",
        arg_if.c_str(),
        arg_of.c_str(),
        arg_bs.c_str(),
        "status=progress"
    };
    if (!conv_arg.empty()) args.push_back(conv_arg.c_str());
    if (!oflag_arg.empty()) args.push_back(oflag_arg.c_str());
    args.push_back(nullptr);

    std::cout << Color::Green
              << tr(lang, "[*] Пишу образ на ", "[*] Writing image to ", "[*] Escribiendo imagen en ")
              << target.path << "...\n\n" << Color::Reset;

    pid_t pid = fork();
    if (pid == 0) {
        execvp("dd", const_cast<char* const*>(args.data()));
        perror("execvp dd");
        _exit(1);
    } else if (pid > 0) {
        int status = 0;
        waitpid(pid, &status, 0);

        if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
            std::cout << Color::Cyan
                      << tr(lang, "\n[*] Делаю sync()...\n", "\n[*] Running sync()...\n", "\n[*] Ejecutando sync()...\n")
                      << Color::Reset;
            sync();
            std::cout << Color::Green
                      << tr(lang,
                            "[Готово] Запись завершена, буферы сброшены.",
                            "[Done] Write complete, buffers flushed.",
                            "[Listo] Escritura completada, búferes vaciados.")
                      << Color::Reset << "\n";
        } else {
            std::cerr << Color::Red
                      << tr(lang, "\n[Ошибка] dd завершился с ошибкой.", "\n[Error] dd exited with an error.", "\n[Error] dd finalizó con un error.")
                      << Color::Reset << "\n";
            return 1;
        }
    } else {
        perror("fork");
        return 1;
    }

    return 0;
}