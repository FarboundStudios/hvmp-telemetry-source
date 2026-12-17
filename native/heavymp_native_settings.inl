#include "heavymp_preferences.h"
using SettingsInit = void (*)(Ptr);
using SettingsTick = void (*)(Ptr, float);
using SettingsEvent = bool (*)(Ptr, Ptr, unsigned, Ptr);
SettingsInit originalSettingsInit = nullptr;
SettingsTick originalSettingsTick = nullptr;
SettingsEvent originalSettingsEvent = nullptr;
SettingsInit originalSettingsLayout = nullptr;
std::atomic<unsigned> nativeSettingsTab{1};
int nativeSettingsHelp = 0;
const char* nativePreferenceNames[] = {"Text size",
                                       "Hide delay",
                                       "Always show chat",
                                       "System message colour",
                                       "Chat shortcut",
                                       "Chat width",
                                       "Chat height",
                                       "Horizontal chat position",
                                       "Vertical chat position",
                                       "Show name tags",
                                       "Show player names",
                                       "Show SteamID",
                                       "Name tag range",
                                       "F8 player list width",
                                       "F8 player list height",
                                       "Horizontal player list position",
                                       "Vertical player list position"};
const char* nativePreferenceHints[] = {
    "Set the message size between 12 and 40 pixels using the - and + buttons.",
    "Show new messages for 3 to 60 seconds when auto-hide is enabled.",
    "Keep messages visible or hide them after the selected delay.",
    "Choose the announcement colour with - or +. Player names and VTC tags keep their own colours.",
    "Click the shortcut and press a letter, number or F1–F12. F8 opens the player list. Esc cancels.",
    "Chat window width, from 320 to 1,600 pixels. You can also resize it directly.",
    "Chat window height, from 160 to 1,000 pixels. The minimum depends on the text size.",
    "0% places chat on the left. 100% places it on the right.",
    "0% places chat at the top. 100% places it at the bottom. You can also drag the window.",
    "Show or hide name tags above nearby vehicles.",
    "Show player names when name tags are enabled.",
    "Show SteamID in name tags. A dash appears when the ID is unavailable.",
    "Maximum name tag range: 100, 250, 500 or 1,000 metres.",
    "Largeur de la liste des joueurs ouverte avec F8, entre 640 et 1 600 pixels.",
    "F8 player list height, entre 360 et 1 000 pixels. Vous pouvez aussi redimensionner ses bords.",
    "F8 player list position: 0% on the left, 100% on the right.",
    "Vertical player list position F8 : 0 % en haut, 100 % en bas."};
using ScreenLookup = Ptr (*)(const char**);
ScreenLookup originalScreenLookup = nullptr;
Ptr nativeSettingsDescriptor = 0;
bool nativeSettingsAttempted = false;
Ptr nativeSettingsScreenLookup(const char** name) {
    if (!name || !*name || strcmp(*name, "heavymp.settings"))
        return originalScreenLookup(name);
    if (nativeSettingsDescriptor)
        return nativeSettingsDescriptor;
    if (nativeSettingsAttempted)
        return 0;
    nativeSettingsAttempted = true;
    // Clone a functioning native options page, including its script array. The
    // reflected unit offsets are not the layout of this returned interface.
    const char* templateName = "options.gfx";
    const auto source = originalScreenLookup(&templateName);
    if (!source || *reinterpret_cast<Ptr*>(source) != menuEngine + heavymp_rva(0x22a87a0))
        return 0;
    using Clone = Ptr (*)(Ptr);
    const auto clone = reinterpret_cast<Clone>(menuEngine + heavymp_rva(0x512190))(source);
    if (!clone)
        return 0;
    InterlockedIncrement(reinterpret_cast<LONG*>(clone + 8));
    InterlockedOr(reinterpret_cast<LONG*>(clone + 8), 0x20000000);
    using Assign = Ptr (*)(Ptr, const char**);
    const auto assign = reinterpret_cast<Assign>(menuEngine + heavymp_rva(0xf6360));
    const char* overviewName = "options.overview";
    const auto overview = originalScreenLookup(&overviewName);
    if (!overview)
        return 0;
    // Copy the native overview's string fields with the engine's own string
    // assignment. This preserves its actual localized label and icon verbatim.
    for (unsigned offset = 0x10; offset < 0x118; offset += 8) {
        if (*reinterpret_cast<Ptr*>(overview + offset) != menuEngine + heavymp_rva(0x22238b0) ||
            *reinterpret_cast<Ptr*>(clone + offset) != menuEngine + heavymp_rva(0x22238b0))
            continue;
        const char* value = *reinterpret_cast<const char**>(overview + offset + 8);
        assign(clone + offset, &value);
    }
    bool replaced = false;
    // Identify the existing native script entry by its contents, never by a
    // reflection offset. Restrict probes to native string arrays in the unit.
    for (unsigned offset = 0x100; offset <= 0x190; offset += 8) {
        const auto array = clone + offset;
        if (*reinterpret_cast<Ptr*>(array) != menuEngine + heavymp_rva(0x2227e50) ||
            *reinterpret_cast<size_t*>(array + 0x10) != 1)
            continue;
        const auto element = *reinterpret_cast<Ptr*>(array + 8);
        if (!element || *reinterpret_cast<Ptr*>(element) != menuEngine + heavymp_rva(0x22238b0))
            continue;
        const char* current = *reinterpret_cast<const char**>(element + 8);
        if (!current || strcmp(current, "/ui/options/display.sii"))
            continue;
        // A clone must own distinct elements before any edit is allowed.
        if (element == *reinterpret_cast<Ptr*>(source + offset + 8)) {
            if (menuPolicyLogger)
                menuPolicyLogger(SCS_LOG_TYPE_error,
                                 "[HeavyMP UI] Native settings clone shares script elements; edit rejected.");
            return 0;
        }
        const char* script = "/ui/heavymp/settings.sii";
        assign(element, &script);
        replaced = true;
        if (menuPolicyLogger) {
            char line[180]{};
            sprintf_s(line,
                      "[HeavyMP UI] Native options script replaced at interface array +0x%x; stock script "
                      "preserved.",
                      offset);
            menuPolicyLogger(SCS_LOG_TYPE_message, line);
        }
        break;
    }
    if (!replaced) {
        if (menuPolicyLogger)
            menuPolicyLogger(SCS_LOG_TYPE_error,
                             "[HeavyMP UI] Native options script entry not found; page rejected.");
        return 0;
    }
    nativeSettingsDescriptor = clone;
    if (menuPolicyLogger)
        menuPolicyLogger(SCS_LOG_TYPE_message,
                         "[HeavyMP UI] Dedicated settings descriptor ready: native options icon/locale, one "
                         "UI script /ui/heavymp/settings.sii.");
    return clone;
}
Ptr nativePreferencesRoot(Ptr handler) {
    __try {
        const auto root = *reinterpret_cast<Ptr*>(handler + 0x10);
        return root && *reinterpret_cast<unsigned*>(root + 0x14) == 7800 ? root : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
int nativeSettingsVisibility(Ptr control) {
    __try {
        const auto id = *reinterpret_cast<unsigned*>(control + 0x14);
        if (id < 7901 || id > 7903)
            return -1;
        const auto root = *reinterpret_cast<Ptr*>(control + 0x50);
        if (!root || *reinterpret_cast<unsigned*>(root + 0x14) != 7800)
            return -1;
        return id - 7900 == nativeSettingsTab ? 1 : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}
using PreferencesGet = bool (*)(HeavyMpPreferences*);
using PreferencesAction = bool (*)(int, int);
bool readNativePreferences(HeavyMpPreferences* output) {
    const auto ui = GetModuleHandleW(L"heavymp-ui.dll");
    const auto get =
        ui ? reinterpret_cast<PreferencesGet>(GetProcAddress(ui, "HeavyMpUiPreferencesGet")) : nullptr;
    return get && get(output);
}
bool actNativePreference(int index, int delta) {
    const auto ui = GetModuleHandleW(L"heavymp-ui.dll");
    const auto action =
        ui ? reinterpret_cast<PreferencesAction>(GetProcAddress(ui, "HeavyMpUiPreferencesAction")) : nullptr;
    return action && action(index, delta);
}
void setNativePreferenceText(Ptr root, unsigned id, const char* value) {
    const auto control = menuFind(root, id);
    if (!control)
        return;
    using Text = void (*)(Ptr, const char**, bool);
    reinterpret_cast<Text>(menuEngine + heavymp_rva(0x3acc30))(control, &value, true);
}
void refreshNativePreferences(Ptr handler, bool force = false) {
    const auto root = nativePreferencesRoot(handler);
    if (!root || !menuFind)
        return;
    HeavyMpPreferences snapshot;
    const bool available = readNativePreferences(&snapshot) && snapshot.revision;
    static thread_local Ptr lastRoot = 0;
    static thread_local unsigned revision = 0;
    static thread_local int help = -1;
    const bool valuesChanged = force || lastRoot != root || revision != snapshot.revision,
               hintChanged = force || lastRoot != root || help != nativeSettingsHelp;
    if (!valuesChanged && !hintChanged)
        return;
    lastRoot = root;
    revision = snapshot.revision;
    help = nativeSettingsHelp;
    if (force)
        setNativePreferenceText(root, 10, "HEAVYMP");
    if (hintChanged) {
        const auto index = std::clamp(nativeSettingsHelp, 0, 16);
        setNativePreferenceText(root, 7802, nativePreferenceNames[index]);
        setNativePreferenceText(root, 7803, nativePreferenceHints[index]);
    }
    if (valuesChanged) {
        for (int i = 0; i < 17; ++i) {
            std::string value = available ? std::to_string(snapshot.values[i]) : "Indisponible";
            if (available) {
                const auto v = snapshot.values[i];
                if (i == 2)
                    value = v ? "Yes" : "No";
                else if (i == 3) {
                    const char* colors[] = {"Cyan", "Yellow", "Green", "Pink"};
                    value = colors[std::clamp(v, 0, 3)];
                } else if (i == 4)
                    value = snapshot.binding            ? "Press a key..."
                            : v >= VK_F1 && v <= VK_F12 ? "F" + std::to_string(v - VK_F1 + 1)
                                                        : std::string(1, static_cast<char>(v));
                else if (i >= 9 && i <= 11)
                    value = v ? "Yes" : "No";
                else if (i == 0 || i == 5 || i == 6 || i == 13 || i == 14)
                    value += " px";
                else if (i == 1)
                    value += " s";
                else if (i == 12)
                    value += " m";
                else
                    value += " %";
            }
            setNativePreferenceText(root, 8000 + i, value.c_str());
        }
        setNativePreferenceText(root, 7801,
                                !available         ? "Preferences unavailable."
                                : !snapshot.saved  ? "Could not save. Your previous setting was kept."
                                : snapshot.binding ? "Press a key. Esc cancels."
                                                   : "Changes saved.");
    }
}
void nativeSettingsLayout(Ptr handler) {
    // The stock overview auto-layout assumes list 100 and collapses its frame
    // around the link count. HeavyMP uses a full-page layout with its own rows.
    if (nativePreferencesRoot(handler))
        return;
    originalSettingsLayout(handler);
}
void nativeSettingsInit(Ptr handler) {
    const auto root = nativePreferencesRoot(handler);
    if (root && (!menuFind || !menuFind(root, 100) || !menuFind(root, 40) || !menuFind(root, 50))) {
        if (menuPolicyLogger)
            menuPolicyLogger(SCS_LOG_TYPE_error, "[HeavyMP UI] Native settings contract incomplete "
                                                 "(100/40/50); initialization rejected before stock layout.");
        return;
    }
    originalSettingsInit(handler);
    if (root) {
        nativeSettingsTab = 1;
        nativeSettingsHelp = 0;
        refreshNativePreferences(handler, true);
        if (menuPolicyLogger)
            menuPolicyLogger(SCS_LOG_TYPE_message, "[HeavyMP UI] Native settings page initialized (ETS2 "
                                                   "controls; grouped rows and contextual help).");
    }
}
void nativeSettingsTick(Ptr handler, float delta) {
    originalSettingsTick(handler, delta);
    refreshNativePreferences(handler);
}
bool nativeSettingsEvent(Ptr handler, Ptr control, unsigned event, Ptr payload) {
    const auto root = nativePreferencesRoot(handler);
    if (root && control) {
        const auto id = *reinterpret_cast<unsigned*>(control + 0x14);
        int index = -1;
        if (id >= 9000 && id < 9017)
            index = static_cast<int>(id - 9000);
        else if (id >= 8000 && id < 8017)
            index = static_cast<int>(id - 8000);
        else if (id >= 8100 && id < 8117)
            index = static_cast<int>(id - 8100);
        else if (id >= 8200 && id < 8217)
            index = static_cast<int>(id - 8200);
        if (index >= 0 && (event == 1 || event == 5)) {
            nativeSettingsHelp = index;
            refreshNativePreferences(handler);
            if (event == 5 && id >= 9000)
                return true;
        }
    }
    if (root && control && event == 5) {
        const auto id = *reinterpret_cast<unsigned*>(control + 0x14);
        if (id == 20)
            actNativePreference(-4, 0);
        if (id >= 8501 && id <= 8503) {
            nativeSettingsHelp = id == 8501 ? 0 : id == 8502 ? 5 : 9;
            actNativePreference(-static_cast<int>(id - 8500), 0);
            refreshNativePreferences(handler);
            return true;
        }
        if (id >= 8000 && id < 8017) {
            const int index = static_cast<int>(id - 8000);
            if (index == 4)
                actNativePreference(4, 0);
            else if (index == 2 || index == 3 || index == 9 || index == 10 || index == 11 || index == 12)
                actNativePreference(index, 1);
            return true;
        }
        if (id >= 8100 && id < 8117) {
            actNativePreference(static_cast<int>(id - 8100), 2);
            return true;
        }
        if (id >= 8200 && id < 8217) {
            actNativePreference(static_cast<int>(id - 8200), 1);
            return true;
        }
    }
    return originalSettingsEvent(handler, control, event, payload);
}
