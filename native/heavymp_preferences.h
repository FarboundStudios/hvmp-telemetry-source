#pragma once
// Versioned, fixed-size local ABI between telemetry's native menu and the UI worker.
struct HeavyMpPreferences {
    unsigned version = 1, revision = 0;
    int values[17]{};
    bool binding = false;
    bool saved = true;
};
