#include <vc_core/FactoryPresets.h>

namespace vc {

namespace {
using Params = std::vector<std::pair<std::string, float>>;
struct Fx {
    const char* effect;
    Params params;
};

// A ordem da lista é a ordem de processamento.
Preset make(const char* slug, const char* name, const char* category, const char* icon, const char* description,
            std::vector<Fx> fx) {
    Preset p;
    p.id = std::string("factory.") + slug;
    p.name = name;
    p.category = category;
    p.icon = std::string("builtin:") + icon;
    p.description = description;
    p.created = p.modified = "2026-12-02T00:00:00Z";
    p.factory = true;
    for (auto& f : fx)
        p.effects.push_back({f.effect, true, std::move(f.params)});
    return p;
}
} // namespace

const std::vector<Preset>& factoryPresets() {
    static const std::vector<Preset> list = [] {
        std::vector<Preset> v;
        const char* V = "Vozes";
        const char* E = "Efeitos";

        // ------------------------------------------------------------ vozes
        v.push_back(make("voz.masculina-grave", "Masculina grave", V, "male", "Voz mais grossa, com corpo nos graves.",
                         {{"pitch", {{"pitch", -3}, {"formant", -2}}},
                          {"equalizer", {{"low", 4}, {"lowcut", 70}}},
                          {"compressor", {{"threshold", -22}, {"ratio", 3}, {"makeup", 3}}}}));
        v.push_back(make("voz.masculina-profunda", "Masculina profunda", V, "male",
                         "Voz bem grave e encorpada, estilo locutor de cinema.",
                         {{"pitch", {{"pitch", -6}, {"formant", -4}}},
                          {"equalizer", {{"low", 6}, {"high", -2}, {"lowcut", 60}}},
                          {"compressor", {{"threshold", -22}, {"ratio", 3.5f}, {"makeup", 4}}}}));
        v.push_back(make("voz.masculina-aguda", "Masculina aguda", V, "male",
                         "Voz masculina mais clara e alta, sem perder o timbre.",
                         {{"pitch", {{"pitch", 2}, {"formant", -1}}},
                          {"equalizer", {{"mid", 2}, {"high", 2}, {"lowcut", 90}}},
                          {"compressor", {{"threshold", -22}, {"ratio", 3}, {"makeup", 2}}}}));
        v.push_back(make("voz.feminina", "Feminina", V, "female", "Tom e timbre mais agudos, voz suave e clara.",
                         {{"pitch", {{"pitch", 4}, {"formant", 3}}},
                          {"equalizer", {{"high", 2}, {"lowcut", 120}}},
                          {"compressor", {{"threshold", -22}, {"ratio", 3}, {"makeup", 3}}}}));
        v.push_back(make("voz.infantil", "Infantil estilizada", V, "child",
                         "Voz bem aguda, tipo personagem criança (efeito divertido, não realista).",
                         {{"pitch", {{"pitch", 7}, {"formant", 5}}},
                          {"equalizer", {{"high", 3}, {"lowcut", 200}}},
                          {"compressor", {{"threshold", -22}, {"ratio", 3}, {"makeup", 3}}}}));
        v.push_back(make("voz.robotica", "Robótica", V, "robot", "Voz metálica de robô, com repetição curtinha.",
                         {{"modulation", {{"type", 0}, {"freq", 55}, {"depth", 0.7f}}},
                          {"equalizer", {{"highcut", 6000}}},
                          {"echo", {{"time", 25}, {"feedback", 0.35f}, {"mix", 0.3f}, {"tone", 6000}}}}));
        v.push_back(make("voz.alienigena", "Alienígena", V, "alien", "Voz ondulante de outro mundo.",
                         {{"pitch", {{"pitch", 5}, {"formant", -5}}},
                          {"flanger", {{"rate", 0.4f}, {"depth", 0.8f}, {"feedback", 0.5f}, {"mix", 0.5f}}},
                          {"reverb", {{"size", 0.6f}, {"damping", 0.5f}, {"mix", 0.25f}}}}));
        v.push_back(make("voz.monstro", "Monstro", V, "monster", "Voz rouca, grave e ameaçadora.",
                         {{"pitch", {{"pitch", -8}, {"formant", -6}}},
                          {"distortion", {{"drive", 14}, {"tone", 3000}, {"level", -6}, {"type", 0}}},
                          {"equalizer", {{"low", 6}, {"highcut", 6000}}},
                          {"reverb", {{"size", 0.5f}, {"damping", 0.5f}, {"mix", 0.2f}}}}));
        v.push_back(make("voz.gigante", "Gigante", V, "giant", "Voz enorme, lenta e com eco de caverna.",
                         {{"pitch", {{"pitch", -10}, {"formant", -7}}},
                          {"equalizer", {{"low", 6}}},
                          {"echo", {{"time", 120}, {"feedback", 0.3f}, {"mix", 0.25f}, {"tone", 4000}}},
                          {"reverb", {{"size", 0.8f}, {"damping", 0.6f}, {"mix", 0.3f}}}}));
        v.push_back(make("voz.desenho", "Personagem de desenho", V, "cartoon", "Voz animada e brilhante, de desenho.",
                         {{"pitch", {{"pitch", 5}, {"formant", 2}}},
                          {"equalizer", {{"high", 3}}},
                          {"chorus", {{"rate", 1.2f}, {"depth", 2}, {"mix", 0.3f}}}}));
        v.push_back(make("voz.sintetica", "Sintética", V, "synth", "Voz de computador, levemente metálica e larga.",
                         {{"modulation", {{"type", 0}, {"freq", 150}, {"depth", 0.35f}}},
                          {"equalizer", {{"highcut", 8000}}},
                          {"chorus", {{"rate", 0.8f}, {"depth", 3}, {"mix", 0.4f}}}}));
        v.push_back(make("voz.narrador", "Narrador", V, "narrator", "Voz de locução: corpo, clareza e pouca sala.",
                         {{"gate", {{"threshold", -55}, {"attack", 2}, {"release", 150}, {"range", -40}}},
                          {"equalizer", {{"low", 3}, {"mid", 1}, {"lowcut", 80}}},
                          {"compressor", {{"threshold", -24}, {"ratio", 3.5f}, {"makeup", 4}}},
                          {"reverb", {{"size", 0.2f}, {"damping", 0.6f}, {"mix", 0.08f}}}}));
        v.push_back(make("voz.distorcida", "Distorcida", V, "distortion", "Voz suja e agressiva.",
                         {{"distortion", {{"drive", 22}, {"tone", 4000}, {"level", -9}, {"type", 1}}},
                          {"equalizer", {{"mid", 3}, {"lowcut", 150}}}}));

        // ------------------------------------------------------------ efeitos
        v.push_back(make("efeito.radio-comunicador", "Rádio comunicador", E, "radio",
                         "Som de rádio de policial/militar: faixa estreita e chiado leve.",
                         {{"equalizer", {{"mid", 4}, {"lowcut", 400}, {"highcut", 3200}}},
                          {"distortion", {{"drive", 8}, {"tone", 4000}, {"level", -6}, {"type", 1}}},
                          {"compressor", {{"threshold", -24}, {"ratio", 8}, {"makeup", 6}}}}));
        v.push_back(make("efeito.megafone", "Megafone", E, "megaphone", "Voz de megafone, estridente e comprimida.",
                         {{"equalizer", {{"mid", 6}, {"lowcut", 500}, {"highcut", 4000}}},
                          {"distortion", {{"drive", 14}, {"tone", 4500}, {"level", -8}, {"type", 1}}},
                          {"compressor", {{"threshold", -22}, {"ratio", 10}, {"makeup", 6}}},
                          {"echo", {{"time", 90}, {"feedback", 0.15f}, {"mix", 0.15f}, {"tone", 4000}}}}));
        v.push_back(make("efeito.telefone", "Telefone", E, "phone", "Som de ligação antiga: só a faixa de voz (300 Hz a 3,4 kHz).",
                         {{"equalizer", {{"mid", 4}, {"lowcut", 300}, {"highcut", 3400}}},
                          {"compressor", {{"threshold", -24}, {"ratio", 4}, {"makeup", 4}}}}));
        v.push_back(make("efeito.eco", "Eco", E, "echo", "Ecos que se repetem e vão sumindo.",
                         {{"echo", {{"time", 380}, {"feedback", 0.5f}, {"mix", 0.45f}, {"tone", 5000}}}}));
        v.push_back(make("efeito.reverberacao", "Reverberação", E, "reverb", "Ambiente grande, como uma igreja ou ginásio.",
                         {{"reverb", {{"size", 0.85f}, {"damping", 0.4f}, {"mix", 0.45f}}}}));
        v.push_back(make("efeito.distorcao", "Distorção", E, "distortion", "Distorção de guitarra na voz.",
                         {{"distortion", {{"drive", 25}, {"tone", 5000}, {"level", -9}, {"type", 0}}}}));
        v.push_back(make("efeito.subaquatica", "Subaquática", E, "water", "Voz abafada e ondulante, como debaixo d'água.",
                         {{"equalizer", {{"low", 4}, {"highcut", 2000}}},
                          {"chorus", {{"rate", 0.5f}, {"depth", 6}, {"mix", 0.6f}}},
                          {"flanger", {{"rate", 0.15f}, {"depth", 0.8f}, {"feedback", 0.6f}, {"mix", 0.4f}}},
                          {"reverb", {{"size", 0.5f}, {"damping", 0.8f}, {"mix", 0.3f}}}}));
        v.push_back(make("efeito.espacial", "Espacial", E, "space", "Voz flutuando no espaço, com ecos longos.",
                         {{"flanger", {{"rate", 0.1f}, {"depth", 0.6f}, {"feedback", 0.3f}, {"mix", 0.3f}}},
                          {"echo", {{"time", 500}, {"feedback", 0.55f}, {"mix", 0.35f}, {"tone", 4000}}},
                          {"reverb", {{"size", 0.95f}, {"damping", 0.3f}, {"mix", 0.5f}}}}));
        v.push_back(make("efeito.metalica", "Metálica", E, "metal", "Timbre de lata, brilhante e cortante.",
                         {{"modulation", {{"type", 0}, {"freq", 400}, {"depth", 0.6f}}},
                          {"equalizer", {{"high", 4}}},
                          {"flanger", {{"rate", 0.3f}, {"depth", 0.6f}, {"feedback", 0.7f}, {"mix", 0.5f}}}}));
        v.push_back(make("efeito.criatura", "Criatura", E, "creature", "Rosnado grave e trêmulo de criatura.",
                         {{"pitch", {{"pitch", -5}, {"formant", -3}}},
                          {"distortion", {{"drive", 10}, {"tone", 3500}, {"level", -6}, {"type", 0}}},
                          {"modulation", {{"type", 1}, {"freq", 7}, {"depth", 0.4f}}},
                          {"reverb", {{"size", 0.4f}, {"damping", 0.5f}, {"mix", 0.15f}}}}));
        v.push_back(make("efeito.transmissao-antiga", "Transmissão antiga", E, "tape",
                         "Gravação velha de rádio: faixa estreita, chiado e oscilação.",
                         {{"distortion", {{"drive", 6}, {"tone", 4000}, {"level", -4}, {"type", 0}}},
                          {"modulation", {{"type", 1}, {"freq", 5}, {"depth", 0.2f}}},
                          {"equalizer", {{"lowcut", 250}, {"highcut", 3800}}},
                          {"compressor", {{"threshold", -24}, {"ratio", 4}, {"makeup", 4}}}}));
        v.push_back(make("efeito.terror", "Terror", E, "ghost", "Voz sombria com eco e sala vazia.",
                         {{"pitch", {{"pitch", -4}, {"formant", -3}}},
                          {"chorus", {{"rate", 0.3f}, {"depth", 5}, {"mix", 0.4f}}},
                          {"echo", {{"time", 260}, {"feedback", 0.5f}, {"mix", 0.35f}, {"tone", 4000}}},
                          {"reverb", {{"size", 0.9f}, {"damping", 0.5f}, {"mix", 0.45f}}}}));
        return v;
    }();
    return list;
}

} // namespace vc
