#pragma once

// The editor enumerates page IDs through Qt. Keep fixed-layout adapters
// inside their existing limits, regardless of what the wire can represent.
namespace reader_order {
enum class Profile { Legacy, Editor };
constexpr int originalLimit(Profile profile) {
    return profile == Profile::Editor ? 256 : 16;
}
constexpr int captureLimit(Profile profile) {
    return originalLimit(profile) + 1;
}
}
