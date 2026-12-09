#include "linux/ZZhuyinIBusEngine.h"

#include <cstring>
#include <ibus.h>
#include <iostream>

#ifndef ZZHUYIN_VERSION_STRING
#define ZZHUYIN_VERSION_STRING "0.3.8"
#endif

namespace {

void OnBusDisconnected(IBusBus* bus, gpointer user_data) {
    (void)bus;
    (void)user_data;
    ibus_quit();
}

} // namespace

int main(int argc, char* argv[]) {
    bool is_ibus = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--ibus") == 0 || std::strcmp(argv[i], "-i") == 0) {
            is_ibus = true;
        }
    }

    ibus_init();

    IBusBus* bus = ibus_bus_new();
    if (!bus || !ibus_bus_is_connected(bus)) {
        std::cerr << "ibus-engine-zzhuyin: failed to connect to IBus daemon.\n";
        if (bus) {
            g_object_unref(bus);
        }
        return 1;
    }

    g_signal_connect(bus, "disconnected", G_CALLBACK(OnBusDisconnected), nullptr);

    IBusFactory* factory = ibus_factory_new(ibus_bus_get_connection(bus));
    if (!factory) {
        std::cerr << "ibus-engine-zzhuyin: failed to create IBusFactory.\n";
        g_object_unref(bus);
        return 1;
    }

    ibus_factory_add_engine(factory, "zzhuyin", ZZHUYIN_TYPE_IBUS_ENGINE);

    if (is_ibus) {
        ibus_bus_request_name(bus, "org.freedesktop.IBus.ZZhuyin", 0);
    } else {
        IBusComponent* component = ibus_component_new(
            "com.buglife.ibus.zzhuyin",
            "ZZhuyin Traditional Bopomofo Input Method",
            ZZHUYIN_VERSION_STRING,
            "Apache-2.0 WITH Commons-Clause",
            "ZZhuyin Contributors",
            "https://github.com/BuglifeStudio/ZZhuyin",
            "",
            "ibus-zzhuyin");
        g_object_ref_sink(component);

        IBusEngineDesc* desc = ibus_engine_desc_new(
            "zzhuyin",
            "Z注音 (ZZhuyin)",
            "Traditional Windows 7 style Zhuyin (Bopomofo) input method",
            "zh_TW",
            "Apache-2.0 WITH Commons-Clause",
            "ZZhuyin Contributors",
            "zzhuyin",
            "us");
        ibus_component_add_engine(component, desc);
        ibus_bus_register_component(bus, component);
        g_object_unref(component);
    }

    zzhuyin::linux_ibus::StartConfigMonitor();
    zzhuyin::linux_ibus::StartIpcServer();
    ibus_main();
    zzhuyin::linux_ibus::StopIpcServer();
    zzhuyin::linux_ibus::StopConfigMonitor();

    g_object_unref(factory);
    g_object_unref(bus);
    return 0;
}
