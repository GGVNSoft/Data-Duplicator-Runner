#pragma once

#include <QString>
#include <QStringList>
#include <QVector>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>

namespace fs = std::filesystem;

struct BlockDevice {
    QString name;           // Например: sdb
    QString path;           // Например: /dev/sdb
    QString model;          // Модель накопителя
    uint64_t size_bytes = 0;
    bool removable = false;
    bool is_system = false;

    QString formattedSize() const {
        const char* units[] = {"B", "KB", "MB", "GB", "TB"};
        int idx = 0;
        double sz = static_cast<double>(size_bytes);
        while (sz >= 1024.0 && idx < 4) {
            sz /= 1024.0;
            idx++;
        }
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(2) << sz << " " << units[idx];
        return QString::fromStdString(oss.str());
    }
};

class DeviceScanner {
public:
    static QVector<BlockDevice> scan() {
        QVector<BlockDevice> devices;
        const fs::path sys_block("/sys/block");
        if (!fs::exists(sys_block)) return devices;

        for (const auto& entry : fs::directory_iterator(sys_block)) {
            std::string name = entry.path().filename().string();
            if (name.find("loop") == 0 || name.find("ram") == 0 ||
                name.find("zram") == 0 || name.find("dm-") == 0) {
                continue;
                }

                std::string size_str = readLine(entry.path() / "size");
            if (size_str.empty()) continue;

            uint64_t sectors = 0;
            try {
                sectors = std::stoull(size_str);
            } catch (...) {
                continue;
            }
            if (sectors == 0) continue;

            BlockDevice dev;
            dev.name = QString::fromStdString(name);
            dev.path = "/dev/" + dev.name;
            dev.size_bytes = sectors * 512ULL;
            dev.removable = (readLine(entry.path() / "removable") == "1");
            dev.is_system = isSystemDrive(name);

            std::string vendor = readLine(entry.path() / "device/vendor");
            std::string model = readLine(entry.path() / "device/model");
            std::string full_model = trim(vendor + " " + model);
            dev.model = full_model.empty() ? "Unknown Drive" : QString::fromStdString(full_model);

            devices.push_back(dev);
        }

        std::sort(devices.begin(), devices.end(), [](const BlockDevice& a, const BlockDevice& b) {
            if (a.removable != b.removable) return a.removable > b.removable;
            return a.name < b.name;
        });

        return devices;
    }

    static QStringList getMountedPartitions(const QString& dev_name) {
        QStringList parts;
        std::ifstream mounts("/proc/mounts");
        std::string device, mountpoint;
        std::string prefix = "/dev/" + dev_name.toStdString();

        while (mounts >> device >> mountpoint) {
            std::string dummy;
            std::getline(mounts, dummy);
            if (device.find(prefix) == 0) {
                parts << QString::fromStdString(device);
            }
        }
        parts.removeDuplicates();
        return parts;
    }

private:
    static std::string trim(const std::string& str) {
        size_t first = str.find_first_not_of(" \t\n\r");
        if (first == std::string::npos) return "";
        size_t last = str.find_last_not_of(" \t\n\r");
        return str.substr(first, (last - first + 1));
    }

    static std::string readLine(const fs::path& path) {
        std::ifstream file(path);
        std::string line;
        if (file.is_open() && std::getline(file, line)) {
            return trim(line);
        }
        return "";
    }

    static bool isSystemDrive(const std::string& dev_name) {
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
};
