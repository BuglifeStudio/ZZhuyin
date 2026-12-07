# ZZhuyin 專案開發規範

- 在 ZZhuyin 專案中，凡是涉及 UI 或使用者互動的功能，都要同步實作在 Windows (TSF)、macOS (IMK) 與 Linux (IBus/GTK4) 三個平台。
  - **Windows (TSF)**：`src/tsf/`（例如 `settings_dlg.cpp`、`text_service.cpp`、`lang_bar.cpp`）
  - **macOS (IMK)**：`src/macos/`（例如 `MacSettingsWindow.mm`、`ZZhuyinInputController.mm`）
  - **Linux (IBus/GTK4)**：`src/linux/`（例如 `src/linux/setup/main.cpp`、`src/linux/ZZhuyinIBusEngine.cpp`）
- 平台無關的邏輯優先抽離至 `src/shared/` 或 `src/core/` 共用並撰寫單元測試。
- 避免引入額外的外部建置相依套件，優先使用各平台既有系統框架／函式庫。
