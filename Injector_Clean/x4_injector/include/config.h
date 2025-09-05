#pragma once
#include <string>

namespace injector::config {
    struct Settings {
        bool probe_enabled = true;
        bool allow_writes = false;
        bool verbose_json = false;
        std::wstring injector_ini_path;
    };

    const Settings& load();
}
