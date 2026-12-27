#include "AudioVisualizer.h"

#include <shared/common/audio_protocol.h>
#include <shared/matrix/diagnostics.h>
#include <shared/matrix/runtime_inputs.h>
#include <spdlog/spdlog.h>

#include "AudioPreviewProvider.h"
#include "scenes/AmbientMusicScenes.h"
#include "scenes/AudioSpectrumScene.h"
#include "scenes/GenreVistaScenes.h"
#include "scenes/HipHopScenes.h"
#include "scenes/LaserParticleScenes.h"
#include "scenes/MusicDirectorScene.h"
#include "scenes/MusicVistaScenes.h"
#include "scenes/PartyScenes.h"

using namespace Scenes;

REGISTER_PLUGIN(AudioVisualizer, AudioVisualizer)

std::vector<std::unique_ptr<ImageProviderWrapper>> AudioVisualizer::create_image_providers()
{
    return {};
}

std::vector<std::unique_ptr<Previews::DataProvider>> AudioVisualizer::create_preview_data_providers()
{
    std::vector<std::unique_ptr<Previews::DataProvider>> providers;
    providers.push_back(std::make_unique<AudioPreviewProvider>());
    return providers;
}

std::vector<std::unique_ptr<SceneWrapper>> AudioVisualizer::create_scenes()
{
    std::vector<std::unique_ptr<SceneWrapper>> created;
    created.push_back(std::make_unique<AudioSpectrumSceneWrapper>());
    created.push_back(std::make_unique<MusicDirectorSceneWrapper>());
    created.push_back(std::make_unique<AudioRidgelineSceneWrapper>());
    created.push_back(std::make_unique<AudioPondSceneWrapper>());
    created.push_back(std::make_unique<AudioSkylineSceneWrapper>());
    created.push_back(std::make_unique<AudioPlanetSceneWrapper>());
    created.push_back(std::make_unique<AudioCampfireSceneWrapper>());
    created.push_back(std::make_unique<AudioLighthouseSceneWrapper>());
    created.push_back(std::make_unique<AudioStageSceneWrapper>());
    created.push_back(std::make_unique<AudioNightDriveSceneWrapper>());
    created.push_back(std::make_unique<AudioRainWindowSceneWrapper>());
    created.push_back(std::make_unique<AudioBoomboxSceneWrapper>());
    created.push_back(std::make_unique<AudioVolcanoSceneWrapper>());
    created.push_back(std::make_unique<AudioFestivalSceneWrapper>());
    created.push_back(std::make_unique<AudioDiscoSceneWrapper>());
    created.push_back(std::make_unique<AudioSkateparkSceneWrapper>());
    created.push_back(std::make_unique<AudioStormFrontSceneWrapper>());
    created.push_back(std::make_unique<AudioDrumKitSceneWrapper>());
    created.push_back(std::make_unique<AudioTeslaCoilSceneWrapper>());
    created.push_back(std::make_unique<AudioRollerRinkSceneWrapper>());
    created.push_back(std::make_unique<AudioMarinaSunsetSceneWrapper>());
    created.push_back(std::make_unique<AudioStringLightsSceneWrapper>());
    created.push_back(std::make_unique<AudioCassetteSceneWrapper>());
    created.push_back(std::make_unique<AudioGraffitiWallSceneWrapper>());
    created.push_back(std::make_unique<AudioLowriderSceneWrapper>());
    created.push_back(std::make_unique<AudioBlockPartySceneWrapper>());
    created.push_back(std::make_unique<AudioTurntableSceneWrapper>());
    created.push_back(std::make_unique<AudioLaserRigSceneWrapper>());
    created.push_back(std::make_unique<AudioParticleStormSceneWrapper>());
    created.push_back(std::make_unique<AudioSpectrumWallSceneWrapper>());
    created.push_back(std::make_unique<AudioFeedbackVortexSceneWrapper>());
    created.push_back(std::make_unique<AudioKineticTubesSceneWrapper>());
    return created;
}

std::optional<std::string> AudioVisualizer::before_server_init()
{
    AudioState::clear();
    spdlog::debug("Starting rich music-analysis UDP receiver");
    return std::nullopt;
}

std::optional<std::string> AudioVisualizer::pre_exit()
{
    AudioState::clear();
    spdlog::debug("Stopping rich music-analysis UDP receiver");
    return std::nullopt;
}

AudioState::Snapshot AudioVisualizer::get_audio_state() const
{
    return AudioState::snapshot();
}

bool AudioVisualizer::on_udp_packet(uint8_t pluginId, const uint8_t* data, size_t size)
{
    if (pluginId != 0x01)
        return false;

    AudioProtocol::Frame frame;
    std::string error;
    if (!AudioProtocol::decode(std::span<const uint8_t>(data, size), frame, &error)) {
        Diagnostics::RuntimeDiagnostics::instance().record_audio_decode_error();
        spdlog::warn("Rejected music-analysis packet: {}", error);
        return false;
    }

    Diagnostics::RuntimeDiagnostics::instance().record_audio_packet(frame.sequence);
    AudioState::update(frame);
    send_tempo_hint();

    return true;
}

void AudioVisualizer::send_tempo_hint()
{
    // Repeated, so a reconnected desktop learns it and a stale one expires.
    const auto now = std::chrono::steady_clock::now();
    if (now < next_tempo_hint_)
        return;
    next_tempo_hint_ = now + std::chrono::seconds(2);

    const auto inputs = RuntimeInputs::snapshot();
    double bpm = 0.0;
    if (inputs.available(RuntimeInputIds::SpotifyPlayback) && inputs.available(RuntimeInputIds::MusicTempo) &&
        inputs.text(RuntimeInputIds::SpotifyPlayback, "track_id") == inputs.text(RuntimeInputIds::MusicTempo, "track_id"))
        bpm = inputs.number(RuntimeInputIds::MusicTempo, "bpm").value_or(0.0);
    send_msg_to_desktop("tempo:" + std::to_string(bpm));
}
