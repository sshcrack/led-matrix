#pragma once

#include <shared/common/macro.h>
#include <shared/common/udp/packet.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace RemoteRenderProtocol {

inline constexpr std::uint8_t PluginId = 0x05;
// v4 replaces source fingerprints with explicit per-scene data contracts.
// Bump for incompatible command, runtime-input, audio or frame-wire changes.
inline constexpr std::uint8_t Version = 4;
inline constexpr std::size_t HeaderBytes = 21;
inline constexpr std::size_t ChunkBytes = 1200;

/// Additive capabilities a worker lists in its heartbeat's `features` array.
/// The Pi only uses a capability the connected worker advertised, so older
/// workers keep receiving the original encoding.
namespace Features {
/// The transition start command may carry the outgoing frame as `from_base64`
/// (base64 of the RGB888 bytes) instead of `from` (a JSON array of numbers).
/// The array costs the Pi tens of milliseconds to build and is ~2.7x larger.
inline constexpr std::string_view TransitionSnapshotBase64 = "transition_snapshot_base64";
/// The transition start command may reference a frame the worker sent itself
/// (`from_frame: {session, sequence}`) instead of carrying the pixels. The
/// worker keeps a short history of sent frames for this.
inline constexpr std::string_view TransitionFromFrame = "transition_from_frame";
}  // namespace Features

SHARED_COMMON_API std::string encode_base64(std::span<const std::uint8_t> bytes);
/// Empty on malformed input (wrong length, invalid characters or padding).
SHARED_COMMON_API std::optional<std::vector<std::uint8_t>> decode_base64(std::string_view text);

class SHARED_COMMON_API FramePacket final : public UdpPacket {
public:
    FramePacket(std::uint32_t session, std::uint32_t sequence, std::uint16_t width, std::uint16_t height, std::uint16_t chunk_index,
                std::uint16_t chunk_count, std::uint32_t byte_offset, std::vector<std::uint8_t> chunk, std::uint8_t packet_id = PluginId,
                std::uint8_t header_version = Version);

    [[nodiscard]] std::vector<std::uint8_t> toData() const override;

private:
    std::uint8_t header_version_;
    std::uint32_t session_;
    std::uint32_t sequence_;
    std::uint16_t width_;
    std::uint16_t height_;
    std::uint16_t chunk_index_;
    std::uint16_t chunk_count_;
    std::uint32_t byte_offset_;
    std::vector<std::uint8_t> chunk_;
};

/// Light a scene adds to the rear halo, sent beside its frames. Additive: the worker only
/// sends it while the matrix asks for it (`halo_layer: true` in start/state commands), which
/// older matrices never do. The first byte can never be a frame header's version.
inline constexpr std::uint8_t HaloMarker = 0xA1;
inline constexpr std::size_t HaloHeaderBytes = 10;

struct HaloLight {
    std::uint32_t session = 0;
    std::uint32_t sequence = 0;
    std::vector<std::uint8_t> rgb;  ///< evenly spaced around the frame, square roots of linear light
};

class SHARED_COMMON_API HaloPacket final : public UdpPacket {
public:
    explicit HaloPacket(HaloLight light) : UdpPacket(PluginId), light_(std::move(light)) {}
    [[nodiscard]] std::vector<std::uint8_t> toData() const override;

private:
    HaloLight light_;
};

[[nodiscard]] SHARED_COMMON_API bool is_halo_packet(const std::uint8_t* data, std::size_t size);
/// Empty when the payload is not a complete halo packet.
[[nodiscard]] SHARED_COMMON_API std::optional<HaloLight> parse_halo_packet(const std::uint8_t* data, std::size_t size);

/// Split one RGB888 frame into MTU-safe datagrams. The matrix receiver keeps
/// only the newest complete frame, so packet loss costs freshness rather than
/// building a latency queue.
SHARED_COMMON_API std::vector<std::unique_ptr<UdpPacket>> make_frame_packets(
    std::uint32_t session, std::uint32_t sequence,
    std::uint16_t width, std::uint16_t height,
    std::span<const std::uint8_t> rgb);

/// The same chunk layout for another UDP stream (`packet_id`) whose header
/// starts with `header_version` (see FrameStream).
SHARED_COMMON_API std::vector<std::unique_ptr<UdpPacket>> make_frame_packets(std::uint8_t packet_id, std::uint8_t header_version,
                                                                             std::uint32_t session, std::uint32_t sequence,
                                                                             std::uint16_t width, std::uint16_t height,
                                                                             std::span<const std::uint8_t> rgb);

} // namespace RemoteRenderProtocol
