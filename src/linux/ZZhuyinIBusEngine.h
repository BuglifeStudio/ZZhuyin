#pragma once

#include <ibus.h>

G_BEGIN_DECLS

#define ZZHUYIN_TYPE_IBUS_ENGINE (zzhuyin_ibus_engine_get_type())
#define ZZHUYIN_IBUS_ENGINE(obj) \
    (G_TYPE_CHECK_INSTANCE_CAST((obj), ZZHUYIN_TYPE_IBUS_ENGINE, ZZhuyinIBusEngine))

typedef struct _ZZhuyinIBusEngine ZZhuyinIBusEngine;
typedef struct _ZZhuyinIBusEngineClass ZZhuyinIBusEngineClass;

GType zzhuyin_ibus_engine_get_type(void);

G_END_DECLS

namespace zzhuyin::linux_ibus {

// Starts watching ~/.config/zzhuyin/config.yaml for live configuration reloads.
void StartConfigMonitor();

// Stops the configuration file monitor and releases GLib resources.
void StopConfigMonitor();

// Starts the local Unix socket IPC server under $XDG_RUNTIME_DIR/zzhuyin-ibus.sock.
void StartIpcServer();

// Stops the local IPC server and removes the socket file.
void StopIpcServer();

} // namespace zzhuyin::linux_ibus
