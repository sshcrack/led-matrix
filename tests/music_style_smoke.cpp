// Music style: genre mapping, metadata/audio fusion and style-aware casting.
#include <iostream>
#include <memory>

#include "matrix_control/AutomaticDirector.h"
#include "shared/matrix/input_ids.h"
#include "shared/matrix/music_style.h"
#include "shared/matrix/runtime_inputs.h"

namespace {
int failures = 0;
void check(bool ok, const char* what)
{
    if (!ok) {
        std::cerr << "FAIL: " << what << '\n';
        ++failures;
    }
}

MusicStyle::Style dominant(const MusicStyle::Weights& w)
{
    int best = 0;
    for (int i = 1; i < MusicStyle::StyleCount; ++i)
        if (w[i] > w[best]) best = i;
    return static_cast<MusicStyle::Style>(best);
}

class StyledScene final : public Scenes::Scene {
public:
    StyledScene(std::string name, std::vector<std::string> tags, float intensity = .55f, float motion = -1.0f)
        : name_(std::move(name)), tags_(std::move(tags)), intensity_(intensity), motion_(motion < 0 ? intensity : motion)
    {
        update_default_properties();
        register_properties();
        load_properties(nlohmann::json::object());
    }
    bool render(rgb_matrix::FrameCanvas*) override { return true; }
    void register_properties() override {}
    std::string get_name() const override { return name_; }
    Scenes::SceneDescriptor get_descriptor() const override
    {
        auto d = Scene::get_descriptor();
        d.family = name_;
        d.intensity = intensity_;
        d.motion = motion_;
        d.music_affinity = 1.0f;
        d.performance_cost = .3f;
        d.tags = tags_;
        d.automatic_default = true;
        d.automatic_eligible = true;
        return d;
    }
    tmillis_t get_default_duration() override { return 30000; }
    int get_default_weight() override { return 1; }

private:
    std::string name_;
    std::vector<std::string> tags_;
    float intensity_;
    float motion_;
};

void publish_music(const std::string& genres)
{
    RuntimeInputs::clear_all();
    RuntimeInputs::publish(RuntimeInputIds::Audio,
        {{"loudness", 0.55}, {"loudness_slow", 0.55}, {"loudness_fast", 0.55}, {"bass", 0.5},
         {"beat_confidence", 0.8}, {"tempo_stability", 0.8}, {"silence", false}},
        std::chrono::seconds(5));
    RuntimeInputs::publish(RuntimeInputIds::SpotifyPlayback,
        {{"playing", true}, {"track_id", std::string("t1")}, {"progress_ms", std::int64_t{60000}},
         {"duration_ms", std::int64_t{200000}}},
        std::chrono::seconds(5));
    if (!genres.empty())
        RuntimeInputs::publish(RuntimeInputIds::MusicGenre,
            {{"track_id", std::string("t1")}, {"genres", genres}, {"source", std::string("deezer")}},
            std::chrono::seconds(5));
}
}  // namespace

int main()
{
    using MusicStyle::Style;
    check(dominant(MusicStyle::from_genres({"Electro", "Dance"})) == Style::Edm, "Electro/Dance -> edm");
    check(dominant(MusicStyle::from_genres({"Rap/Hip Hop"})) == Style::HipHop, "Rap/Hip Hop -> hiphop");
    check(dominant(MusicStyle::from_genres({"Singer & Songwriter"})) == Style::Acoustic, "Deezer singer & songwriter -> acoustic");
    check(dominant(MusicStyle::from_genres({"german hip hop", "german indie", "german indie pop"})) != Style::Rock,
          "german indie/rap is not classed as rock");
    check(dominant(MusicStyle::from_genres({"heavy metal"})) == Style::Rock, "heavy metal -> rock");
    check(dominant(MusicStyle::from_genres({"skate punk", "pop punk"})) == Style::Rock, "skate/pop punk -> rock");
    check(dominant(MusicStyle::from_genres({"ndw"})) == Style::Party, "NDW -> party");
    check(dominant(MusicStyle::from_genres({"deutschrap"})) == Style::HipHop, "deutschrap -> hiphop");
    check(dominant(MusicStyle::from_genres({"Chill Out", "Ambient"})) == Style::Chill, "Chill Out -> chill");
    const auto none = MusicStyle::from_genres({"zzz unknown"});
    check(none[0] == 0 && none[1] == 0 && none[3] == 0, "unknown genre stays unclassified");
    check(MusicStyle::split_genres("Rock, Pop ,").size() == 2, "split_genres trims and drops empties");

    // By ear: the analyser reports about the same loudness for a loud club track
    // and a quiet picked guitar, and more kick for the guitar. The low end and
    // the level tell them apart.
    {
        const auto listen = [](float sub, float rms, float kick, float onsetsPerSecond, float bpm) {
            using F = AudioProtocol::Feature;
            MusicStyle::AudioEstimator ear;
            AudioProtocol::Frame f;
            for (int i = 0; i < 90 * 30; ++i) {
                f.onset_counter = static_cast<std::uint64_t>(static_cast<float>(i) / 30.0f * onsetsPerSecond) + 1;
                f.set(F::LoudnessSlow, 0.15f);
                f.set(F::LoudnessFast, 0.18f);
                f.set(F::SubBass, sub);
                f.set(F::Rms, rms);
                f.set(F::Kick, kick);
                f.set(F::BeatConfidence, 0.4f);
                f.set(F::TempoStability, 0.9f);
                f.set(F::Bpm, bpm);
                ear.update(f, 1.0f / 30.0f);
            }
            return ear;
        };
        const auto calm = [](const MusicStyle::Weights& w) { return w[0] + w[5]; };  // chill + acoustic
        const auto club = listen(.92f, 1.0f, .11f, 2.5f, 126.0f), guitar = listen(.68f, .45f, .45f, 4.6f, 152.0f);
        check(club.drive() > .9f && calm(club.weights()) < .3f, "a loud club track does not sound calm");
        check(guitar.drive() < .1f && calm(guitar.weights()) > .5f, "a quiet picked guitar sounds calm");
    }

    {
        const std::vector<std::string> tags{"music", "audio-reactive", "music-showcase", "style:rock"};
        const std::vector<std::shared_ptr<Scenes::Scene>> looks{std::make_shared<StyledScene>("slow", tags, .55f, .36f),
                                                                std::make_shared<StyledScene>("fast", tags, .55f, .64f)};
        const auto pick = [&](double bpm, double confidence) {
            publish_music("Rock");
            RuntimeInputs::publish(RuntimeInputIds::Audio,
                                   {{"loudness_slow", .55},
                                    {"loudness_fast", .55},
                                    {"bass", .5},
                                    {"bpm", bpm},
                                    {"beat_confidence", confidence},
                                    {"tempo_stability", 1.0},
                                    {"silence", false}},
                                   std::chrono::seconds(5));
            AutomaticDirector director(11);
            const auto ranked = director.rank(looks, RuntimeInputs::snapshot());
            return ranked.empty() ? std::string{} : ranked.front().scene->get_name();
        };
        check(pick(80, .9) == "slow" && pick(165, .9) == "fast", "trusted BPM selects matching motion");
        check(pick(80, .1) == pick(165, .1), "weak beat confidence ignores BPM");
        check(pick(0, .9) == pick(120, .9), "missing tempo keeps the neutral motion boost");

        const auto mixed = [](const std::string& genres, double drive) {
            publish_music(genres);
            RuntimeInputs::publish(RuntimeInputIds::Audio,
                                   {{"style_confidence", .45}, {"style_drive", drive}, {"style_acoustic", .1}, {"style_hiphop", .9}},
                                   std::chrono::seconds(5));
            return MusicStyle::describe(RuntimeInputs::snapshot());
        };
        const auto party = mixed("schlagerparty,orchestral", 1.0);
        check(party.dominant == Style::Party && !MusicStyle::calm_music(party, .45f), "strong bass resolves mixed dance genres");
        check(mixed("schlagerparty,orchestral", 0).dominant == Style::Acoustic, "no dance bias without sustained bass");
        check(mixed("orchestral", 1).dominant == Style::Acoustic, "bass alone cannot invent a dance genre");
    }

    // Metadata only counts for the track it was looked up for.
    publish_music("Rock");
    auto info = MusicStyle::describe(RuntimeInputs::snapshot());
    check(info.dominant == Style::Rock && info.confidence > 0.5f, "genre metadata drives the style");
    RuntimeInputs::publish(RuntimeInputIds::SpotifyPlayback,
        {{"playing", true}, {"track_id", std::string("t2")}}, std::chrono::seconds(5));
    info = MusicStyle::describe(RuntimeInputs::snapshot());
    check(info.source.rfind("genre", 0) != 0, "stale genre of the previous track is ignored");

    check(MusicStyle::style_fit(MusicStyle::describe([] { publish_music("Rock"); return RuntimeInputs::snapshot(); }()),
                                {"style:rock"}) > 0.8f, "rock look fits rock");
    check(MusicStyle::style_fit(info, {"music"}, 0.35f) == 0.35f, "untagged looks are neutral");

    // Casting: the style-matched showcase look leads; showcase beats plain music looks.
    std::vector<std::shared_ptr<Scenes::Scene>> scenes{
        std::make_shared<StyledScene>("rock_look", std::vector<std::string>{"music", "audio-reactive", "music-showcase", "style:rock"}),
        std::make_shared<StyledScene>("chill_look", std::vector<std::string>{"music", "audio-reactive", "music-showcase", "style:chill"}),
        std::make_shared<StyledScene>("plain_music", std::vector<std::string>{"music", "audio-reactive"}),
        std::make_shared<StyledScene>("ambient", std::vector<std::string>{"nature"}),
    };
    for (const auto& [genre, expected] : {std::pair{"Rock", "rock_look"}, std::pair{"Chill Out", "chill_look"}}) {
        publish_music(genre);
        AutomaticDirector director(11);
        const auto ranked = director.rank(scenes, RuntimeInputs::snapshot());
        if (ranked.empty()) { check(false, "ranking empty"); continue; }
        check(ranked.front().scene->get_name() == expected, "style-matched showcase look ranks first");
        float plain = 0, ambient = 0;
        for (const auto& c : ranked) {
            if (c.scene->get_name() == "plain_music") plain = c.score;
            if (c.scene->get_name() == "ambient") ambient = c.score;
        }
        check(plain > ambient, "music looks beat ambient looks while music plays");

        // Showcase looks get a longer dwell than plain music looks.
        const auto showcase_ms = director.presentation_duration(ranked.front().scene, RuntimeInputs::snapshot());
        const auto plain_ms = director.presentation_duration(scenes[2], RuntimeInputs::snapshot());
        check(showcase_ms > plain_ms, "showcase looks dwell longer");
    }

    // A drop does not cut a drop-reactive look early in its dwell.
    {
        publish_music("Electro");
        auto drop_look = std::make_shared<StyledScene>(
            "drop_look", std::vector<std::string>{"music", "audio-reactive", "music-showcase", "drop-reactive", "style:edm"}, .5f);
        std::vector<std::shared_ptr<Scenes::Scene>> catalog{drop_look,
            std::make_shared<StyledScene>("hot", std::vector<std::string>{"music", "audio-reactive", "style:edm"}, .95f)};
        AutomaticDirector director(5);
        director.record_played(drop_look);
        auto publish_drop = [](std::int64_t drops) {
            RuntimeInputs::publish(RuntimeInputIds::Audio,
                {{"loudness", 0.55}, {"loudness_slow", 0.55}, {"loudness_fast", 0.55}, {"bass", 0.5},
                 {"beat_confidence", 0.8}, {"tempo_stability", 0.8}, {"drop_counter", drops}, {"silence", false}},
                std::chrono::seconds(5));
        };
        publish_drop(0);
        (void)director.consider_switch(catalog, drop_look, RuntimeInputs::snapshot(), 1000, 50000);
        publish_drop(1);
        const auto op = director.consider_switch(catalog, drop_look, RuntimeInputs::snapshot(), 26000, 50000);
        check(!op.should_switch, "drop-reactive showcase plays through a drop mid-dwell");
    }

    // Energetic party looks stay away from calm music, even when every calmer
    // look is still resting after a recent showing.
    {
        const std::vector<std::string> music{"music", "audio-reactive", "beat-driven", "drop-reactive", "music-showcase"};
        const auto tagged = [&](std::initializer_list<std::string> styles) {
            auto tags = music;
            tags.insert(tags.end(), styles);
            return tags;
        };
        check(MusicStyle::energetic_look(tagged({"style:edm"}), .9f), "a loud edm look is energetic");
        check(!MusicStyle::energetic_look(tagged({"style:edm"}), .5f), "a gentle edm look is not energetic");
        check(!MusicStyle::energetic_look(tagged({"style:party", "style:chill"}), .9f), "a look for chill music is not energetic");
        check(!MusicStyle::energetic_look(tagged({"style:rock"}), .9f), "only party and edm looks count");

        const std::vector<std::shared_ptr<Scenes::Scene>> catalog{
            std::make_shared<StyledScene>("wall", tagged({"style:party", "style:edm"}), .92f),
            std::make_shared<StyledScene>("tubes", tagged({"style:edm"}), .85f),
            std::make_shared<StyledScene>("pond", tagged({"style:chill", "style:acoustic"}), .35f),
            std::make_shared<StyledScene>("skyline", tagged({"style:party", "style:hiphop"}), .55f),
        };
        const auto energetic = [](const std::string& name) { return name == "wall" || name == "tubes"; };
        const auto publish_audio = [](double level, double kick, double chill, double confidence, std::int64_t drops = 0) {
            RuntimeInputs::publish(RuntimeInputIds::Audio,
                                   {{"loudness", level},
                                    {"loudness_slow", level},
                                    {"loudness_fast", level},
                                    {"bass", level},
                                    {"sub_bass", level},
                                    {"kick", kick},
                                    {"onset_strength", kick},
                                    {"beat_strength", kick},
                                    {"beat_confidence", 0.8},
                                    {"tempo_stability", 0.8},
                                    {"drop_counter", drops},
                                    {"style_chill", chill},
                                    {"style_edm", 1.0 - chill},
                                    {"style_confidence", confidence},
                                    {"silence", false}},
                                   std::chrono::seconds(5));
        };
        struct Case {
            const char* genres;
            double level, kick, chill, confidence;
            bool calm;
            const char* what;
        };
        for (const auto& c :
             {Case{"Ambient", .75, .6, .3, .45, true, "chill genre"}, Case{"Folk", .6, .3, .3, .45, true, "acoustic genre"},
              Case{"Pop", .55, .2, .9, .45, true, "pop ballad"}, Case{"Techno", .55, .2, .7, .45, true, "calm song labelled techno"},
              Case{"", .55, .2, .9, .45, true, "calm by ear, no genre"},
              Case{"Techno", .12, .05, .2, .45, true, "quiet stretch of a techno track"}, Case{"Techno", .9, .8, .1, .45, false, "techno"},
              Case{"Dance", .85, .7, .1, .45, false, "dance"}, Case{"", .9, .8, .1, .45, false, "loud electronic music, no genre"}}) {
            bool chosen = false;
            for (std::uint32_t seed = 1; seed <= 40; ++seed) {
                publish_music(c.genres);
                publish_audio(c.level, c.kick, c.chill, c.confidence);
                AutomaticDirector director(seed);
                director.record_played(catalog[2]);
                director.record_played(catalog[3]);
                chosen = chosen || energetic(director.choose(catalog, RuntimeInputs::snapshot(), "skyline").scene->get_name());
            }
            check(chosen != c.calm, c.what);
        }

        // The analyser levels loudness out: driving techno reads as medium
        // energy. Energetic looks still get a fair share of it.
        int shown = 0;
        for (std::uint32_t seed = 1; seed <= 100; ++seed) {
            publish_music("Techno");
            publish_audio(.45, .25, .15, .45);
            AutomaticDirector director(seed);
            shown += energetic(director.choose(catalog, RuntimeInputs::snapshot()).scene->get_name());
        }
        check(shown >= 40, "energetic looks get a fair share of techno at the level the analyser reports");

        // Party mode asks for energy whatever plays.
        publish_music("Ambient");
        publish_audio(.6, .4, .3, .45);
        AutomaticDirector party(3);
        party.set_mode(AutomaticDirector::Mode::Party);
        for (const auto& c : party.rank(catalog, RuntimeInputs::snapshot()))
            if (energetic(c.scene->get_name()))
                check(c.score > 0.0f, "party mode does not hold energetic looks back");

        // Nor does a drop in a calm track cut to one.
        AutomaticDirector calm_drop(9);
        const auto pond = catalog[2];
        calm_drop.record_played(pond);
        const std::vector<std::shared_ptr<Scenes::Scene>> only_loud{pond, catalog[0], catalog[1]};
        (void)calm_drop.consider_switch(only_loud, pond, RuntimeInputs::snapshot(), 1000, 50000);
        publish_audio(.6, .4, .3, .45, 1);
        check(!calm_drop.consider_switch(only_loud, pond, RuntimeInputs::snapshot(), 40000, 50000).should_switch,
              "a drop in calm music does not cut to an energetic look");
    }

    RuntimeInputs::clear_all();
    if (failures == 0)
        std::cout << "music_style_smoke passed\n";
    return failures == 0 ? 0 : 1;
}
