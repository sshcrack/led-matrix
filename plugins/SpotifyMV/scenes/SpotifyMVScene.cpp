#include "SpotifyMVScene.h"

#include <shared/matrix/plugin_loader/loader.h>
#include <shared/matrix/runtime_inputs.h>
#include <shared/matrix/utils/LoadingAnimation.h>
#include <spdlog/spdlog.h>

using namespace Scenes;


std::unique_ptr<Scenes::Scene>
SpotifyMVSceneWrapper::create()
{
  return std::make_unique<SpotifyMVScene>();
}

SpotifyMVScene::SpotifyMVScene() : plugin_(nullptr)
{
  auto plugins = Plugins::PluginManager::instance()->get_plugins();
  for (auto &p : plugins)
  {
    if (auto v = dynamic_cast<SpotifyMVPlugin *>(p))
    {
      plugin_ = v;
      break;
    }
  }
  if (!plugin_)
  {
    spdlog::error("SpotifyMVScene: Failed to find SpotifyMV plugin");
  }
}

void SpotifyMVScene::register_properties()
{
  add_property(search_suffix);
  add_property(fallback_to_lyric_video);
}

Scenes::SceneDescriptor SpotifyMVScene::get_descriptor() const
{
  auto d = Scene::get_descriptor();
  d.automatic_eligible = true;
  d.family = "spotify-video";
  d.tags = {"music", "media", "spotify", "spotify-video", "cinematic", "motion"};
  d.intensity = 0.70f;
  d.motion = 0.86f;
  d.music_affinity = 1.0f;
  // The Pi only copies already-decoded RGB frames. Downloading/decoding is
  // deliberately paid by the desktop plugin, so this is a cheap Pi scene.
  d.performance_cost = 0.18f;
  return d;
}

void SpotifyMVScene::prepare_runtime(const RuntimeInputs::Snapshot& snapshot)
{
  if (!plugin_)
    return;

  if (!snapshot.available(RuntimeInputIds::SpotifyPlayback))
  {
    if (!last_track_id_sent_.empty())
    {
      plugin_->send_msg_to_desktop("stop");
      plugin_->clear_last_track_message();
      last_track_id_sent_.clear();
    }
    return;
  }

  const auto track_id = snapshot.text(RuntimeInputIds::SpotifyPlayback, "track_id").value_or("");
  const auto song = snapshot.text(RuntimeInputIds::SpotifyPlayback, "track").value_or("");
  const auto artist = snapshot.text(RuntimeInputIds::SpotifyPlayback, "artist").value_or("");
  if (track_id.empty() || (song.empty() && artist.empty()) || track_id == last_track_id_sent_)
    return;

  const auto progress_ms = static_cast<long>(
      snapshot.number(RuntimeInputIds::SpotifyPlayback, "progress_ms").value_or(0.0));
  const auto duration_ms = static_cast<long>(
      snapshot.number(RuntimeInputIds::SpotifyPlayback, "duration_ms").value_or(0.0));
  const auto suffix = search_suffix->get();
  const auto fallback = fallback_to_lyric_video->get() ? "true" : "false";
  const auto track_msg = "track:" + track_id + ":" + song + "\n" + artist + "\n" + suffix + "\n" + fallback + "\n"
      + std::to_string(progress_ms) + "\n" + std::to_string(duration_ms);

  // Hidden preparation deliberately does not send pixel packets. The desktop
  // only emits the large UDP stream when `spotifymv` is the active scene.
  // Marked before sending, so the desktop's answer is never overwritten, and not
  // "idle", which render() takes as a reason to ask again on every frame.
  plugin_->mark_requested();
  plugin_->set_last_track_message(track_msg);
  plugin_->send_msg_to_desktop(track_msg);
  last_track_id_sent_ = track_id;
  loading_frame_ = 0;
}

void SpotifyMVScene::after_render_stop()
{
  if (plugin_)
  {
    plugin_->send_msg_to_desktop("stop");
    plugin_->flush_status();
    plugin_->clear_last_track_message();
  }
  waiting_since_.reset();
  // Remember which track was just stopped so hidden automatic preparation does
  // not immediately download it again. A visible manual re-entry below can
  // explicitly restart the same track if desired.
  loading_frame_ = 0;
}

void SpotifyMVScene::render_loading(rgb_matrix::FrameCanvas *canvas, bool is_searching)
{
  uint8_t r = 0, g = 255, b = 0;
  if (is_searching)
  {
    r = 30;
    g = 215;
    b = 96;
  }
  LoadingAnimation::render(canvas, loading_frame_++, r, g, b);
}

bool SpotifyMVScene::render(rgb_matrix::FrameCanvas *canvas)
{
  if (!plugin_)
  {
    spdlog::warn("[SpotifyMVScene] No plugin instance — SpotifyMVScene will not render");
    hold_current_frame();
    return false;
  }

  const auto runtime_inputs = RuntimeInputs::snapshot();
  const auto active_track_id = runtime_inputs.text(RuntimeInputIds::SpotifyPlayback, "track_id").value_or("");
  if (!active_track_id.empty() && active_track_id == last_track_id_sent_ && plugin_->get_status() == "idle")
    last_track_id_sent_.clear();
  prepare_runtime(runtime_inputs);
  if (!runtime_inputs.available(RuntimeInputIds::SpotifyPlayback))
  {
    canvas->Fill(0, 0, 0);
    return true;
  }

  const auto status = plugin_->get_status();
  const bool loading = status == "pending" || status == "searching" || status == "downloading" || status == "processing";
  const bool stale = plugin_->is_stale();
  if (status == "playing" && !stale)
      waiting_since_.reset();

  // A failed video stops sending: its last frame may stay briefly, not for good.
  if (!(stale && (status == "error" || status == "idle")) && plugin_->frames().copy_latest(canvas, canvas->width(), canvas->height())) {
      if (loading || stale)
          LoadingAnimation::render_overlay(canvas, loading_frame_++, 30, 215, 96);
      return true;
  }

  if (status == "playing")
  {
      // The desktop has decoded a frame but the bulk UDP stream may only just
      // have been enabled for the transition. Keep the outgoing matrix frame
      // until the first current-track packet arrives instead of exposing a
      // loader or stale pixels, but not for long: the packets may never come.
      const auto now = std::chrono::steady_clock::now();
      if (!waiting_since_)
          waiting_since_ = now;
      if (now - *waiting_since_ < kFirstPacketGrace) {
          hold_current_frame();
          return true;
      }
  }

  // Never a plain black panel: red when the video failed, green while loading.
  if (status == "error")
      LoadingAnimation::render(canvas, loading_frame_++, 200, 20, 10);
  else
      render_loading(canvas, status == "searching");
  return true;
}
