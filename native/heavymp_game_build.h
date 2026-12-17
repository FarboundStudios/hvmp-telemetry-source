#pragma once
// This is one validated PE image, not an open-ended 1.62 version range.
// Keep the full fingerprint and the in-memory entry/type guards together.
namespace HeavyMpGameBuild {
constexpr char version[] = "1.62.4.2";
constexpr char sha256[] = "a94f930a4321ec4f1e984e4550b72667af50e8ae0a0cb9057c22dfa69755c485";
// American Truck Simulator: its own validated image, with its own address set (see heavymp_rva.h).
constexpr char atsVersion[] = "1.62.3.2";
constexpr char atsSha256[] = "5b464cd13bfe4a1602de1bb9fdad8ef23f2b7a371ae48e9bfcb3634f326291c0";
} // namespace HeavyMpGameBuild
