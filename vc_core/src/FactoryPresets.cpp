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
                         {{"pitch", {{"pitch", 3}, {"formant", -3}}},
                          {"flanger", {{"rate", 0.4f}, {"depth", 0.8f}, {"feedback", 0.3f}, {"mix", 0.3f}}},
                          {"reverb", {{"size", 0.6f}, {"damping", 0.5f}, {"mix", 0.15f}}}}));
        v.push_back(make("voz.monstro", "Monstro", V, "monster", "Voz rouca e áspera, com tremor de rosnado.",
                         {{"pitch", {{"pitch", -5}, {"formant", -3}}},
                          {"distortion", {{"drive", 18}, {"tone", 4000}, {"level", -7}, {"type", 0}}},
                          {"modulation", {{"type", 1}, {"freq", 38}, {"depth", 0.45f}}},
                          {"equalizer", {{"low", 5}, {"mid", 2}, {"highcut", 5000}}},
                          {"reverb", {{"size", 0.3f}, {"damping", 0.5f}, {"mix", 0.12f}}}}));
        v.push_back(make("voz.gigante", "Gigante", V, "giant", "Voz enorme, lenta e com eco de caverna.",
                         {{"pitch", {{"pitch", -10}, {"formant", -7}}},
                          {"equalizer", {{"low", 6}}},
                          {"echo", {{"time", 120}, {"feedback", 0.23f}, {"mix", 0.19f}, {"tone", 4000}}},
                          {"reverb", {{"size", 0.8f}, {"damping", 0.6f}, {"mix", 0.23f}}}}));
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
                         {{"echo", {{"time", 380}, {"feedback", 0.325f}, {"mix", 0.293f}, {"tone", 5000}}}}));
        v.push_back(make("efeito.reverberacao", "Reverberação", E, "reverb", "Ambiente grande, como uma igreja ou ginásio.",
                         {{"reverb", {{"size", 0.85f}, {"damping", 0.4f}, {"mix", 0.225f}}}}));
        v.push_back(make("efeito.distorcao", "Distorção", E, "distortion", "Distorção de guitarra na voz.",
                         {{"distortion", {{"drive", 25}, {"tone", 5000}, {"level", -9}, {"type", 0}}}}));
        v.push_back(make("efeito.subaquatica", "Subaquática", E, "water", "Voz abafada e ondulante, como debaixo d'água.",
                         {{"equalizer", {{"low", 4}, {"highcut", 2000}}},
                          {"chorus", {{"rate", 0.5f}, {"depth", 6}, {"mix", 0.3f}}},
                          {"flanger", {{"rate", 0.15f}, {"depth", 0.8f}, {"feedback", 0.3f}, {"mix", 0.2f}}},
                          {"reverb", {{"size", 0.5f}, {"damping", 0.8f}, {"mix", 0.15f}}}}));
        v.push_back(make("efeito.espacial", "Espacial", E, "space", "Voz varrida por flanger, com eco rítmico, flutuando no espaço.",
                         {{"pitch", {{"pitch", 2}, {"formant", 0}}},
                          {"equalizer", {{"lowcut", 200}}},
                          {"flanger", {{"rate", 0.3f}, {"depth", 0.9f}, {"feedback", 0.7f}, {"mix", 0.6f}}},
                          {"echo", {{"time", 350}, {"feedback", 0.5f}, {"mix", 0.3f}, {"tone", 6000}}},
                          {"reverb", {{"size", 0.7f}, {"damping", 0.4f}, {"mix", 0.25f}}}}));
        v.push_back(make("efeito.metalica", "Metálica", E, "metal", "Timbre de lata, brilhante e cortante.",
                         {{"modulation", {{"type", 0}, {"freq", 400}, {"depth", 0.39f}}},
                          {"equalizer", {{"high", 4}}},
                          {"flanger", {{"rate", 0.3f}, {"depth", 0.6f}, {"feedback", 0.455f}, {"mix", 0.325f}}}}));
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
        v.push_back(make("efeito.terror", "Terror", E, "ghost", "Voz trêmula de medo, com coro, eco e sala vazia.",
                         {{"pitch", {{"pitch", -2}, {"formant", -2}}},
                          {"modulation", {{"type", 1}, {"freq", 5}, {"depth", 0.35f}}},
                          {"equalizer", {{"lowcut", 150}}},
                          {"chorus", {{"rate", 0.4f}, {"depth", 7}, {"mix", 0.4f}}},
                          {"echo", {{"time", 300}, {"feedback", 0.3f}, {"mix", 0.2f}, {"tone", 4000}}},
                          {"reverb", {{"size", 0.9f}, {"damping", 0.4f}, {"mix", 0.35f}}}}));

        // ------------------------------------------------------------ vozes (extras)
        v.push_back(make("voz.idoso", "Idoso", V, "narrator", "Voz de senhor de idade: trêmula, um pouco abafada.",
                         {{"pitch", {{"pitch", 1}, {"formant", -1.5f}}},
                          {"modulation", {{"type", 1}, {"freq", 5.5f}, {"depth", 0.18f}}},
                          {"equalizer", {{"low", -2}, {"high", -3}, {"highcut", 7000}}}}));
        v.push_back(make("voz.idosa", "Idosa", V, "female", "Voz de senhora de idade: aguda e levemente trêmula.",
                         {{"pitch", {{"pitch", 3}, {"formant", 2}}},
                          {"modulation", {{"type", 1}, {"freq", 5.0f}, {"depth", 0.2f}}},
                          {"equalizer", {{"high", -2}, {"lowcut", 150}, {"highcut", 8000}}}}));
        v.push_back(make("voz.adolescente", "Adolescente", V, "child", "Voz jovem, um pouco mais fina e brilhante.",
                         {{"pitch", {{"pitch", 2.5f}, {"formant", 1.5f}}},
                          {"equalizer", {{"high", 2}, {"lowcut", 110}}},
                          {"compressor", {{"threshold", -22}, {"ratio", 3}, {"makeup", 3}}}}));
        v.push_back(make("voz.feminina-grave", "Feminina grave", V, "female", "Voz feminina madura, mais cheia.",
                         {{"pitch", {{"pitch", 2.5f}, {"formant", 2.5f}}},
                          {"equalizer", {{"low", 2}, {"lowcut", 100}}},
                          {"compressor", {{"threshold", -22}, {"ratio", 3}, {"makeup", 3}}}}));

        // ------------------------------------------------------------ streaming e podcast
        const char* S = "Streaming";
        v.push_back(make("stream.podcast-claro", "Podcast claro", S, "narrator",
                         "Voz limpa e presente para podcast: tira ruído de fundo e uniformiza o volume.",
                         {{"gate", {{"threshold", -52}, {"attack", 2}, {"release", 150}, {"range", -30}}},
                          {"equalizer", {{"low", 2}, {"mid", 2}, {"high", 1.5f}, {"lowcut", 80}}},
                          {"compressor", {{"threshold", -22}, {"ratio", 3.5f}, {"attack", 8}, {"release", 150}, {"makeup", 4}}}}));
        v.push_back(make("stream.streamer-energetico", "Streamer energético", S, "star",
                         "Voz forte e brilhante para live: realça médios e agudos e segura os picos.",
                         {{"equalizer", {{"mid", 3}, {"high", 3}, {"lowcut", 90}}},
                          {"compressor", {{"threshold", -20}, {"ratio", 4}, {"attack", 5}, {"release", 100}, {"makeup", 5}}},
                          {"reverb", {{"size", 0.15f}, {"damping", 0.6f}, {"mix", 0.06f}}}}));
        v.push_back(make("stream.locutor-fm", "Locutor de rádio FM", S, "radio",
                         "Graves cheios e compressão pesada, voz de rádio.",
                         {{"equalizer", {{"low", 5}, {"mid", 1}, {"high", 2}, {"lowcut", 70}}},
                          {"compressor", {{"threshold", -26}, {"ratio", 5}, {"attack", 4}, {"release", 90}, {"makeup", 6}}},
                          {"reverb", {{"size", 0.12f}, {"damping", 0.7f}, {"mix", 0.05f}}}}));
        v.push_back(make("stream.asmr", "ASMR suave", S, "heart", "Voz íntima, macia e bem de pertinho.",
                         {{"gate", {{"threshold", -60}, {"attack", 3}, {"release", 200}, {"range", -25}}},
                          {"equalizer", {{"low", 1}, {"high", -3}, {"lowcut", 60}, {"highcut", 14000}}},
                          {"compressor", {{"threshold", -30}, {"ratio", 2.5f}, {"attack", 15}, {"release", 200}, {"makeup", 8}}},
                          {"reverb", {{"size", 0.3f}, {"damping", 0.7f}, {"mix", 0.12f}}}}));
        v.push_back(make("stream.reuniao-limpa", "Reunião limpa", S, "mic",
                         "Fala inteligível para chamadas: corta grave e chiado, mantém a clareza.",
                         {{"gate", {{"threshold", -48}, {"attack", 2}, {"release", 120}, {"range", -35}}},
                          {"equalizer", {{"mid", 2}, {"lowcut", 120}, {"highcut", 9000}}},
                          {"compressor", {{"threshold", -24}, {"ratio", 4}, {"attack", 6}, {"release", 120}, {"makeup", 5}}}}));
        v.push_back(make("stream.comercial", "Voz de comercial", S, "megaphone", "Voz de propaganda: grave, forte e bem articulada.",
                         {{"pitch", {{"pitch", -1}, {"formant", -1}}},
                          {"equalizer", {{"low", 4}, {"mid", 2}, {"lowcut", 80}}},
                          {"compressor", {{"threshold", -24}, {"ratio", 4}, {"attack", 5}, {"release", 100}, {"makeup", 5}}},
                          {"reverb", {{"size", 0.1f}, {"damping", 0.7f}, {"mix", 0.04f}}}}));

        // ------------------------------------------------------------ cinema
        const char* C = "Cinema";
        v.push_back(make("cinema.trailer-epico", "Trailer épico", C, "giant", "Voz grave de trailer de cinema, com cauda grande.",
                         {{"pitch", {{"pitch", -5}, {"formant", -4}}},
                          {"equalizer", {{"low", 7}, {"high", 1}, {"lowcut", 50}}},
                          {"compressor", {{"threshold", -24}, {"ratio", 4}, {"attack", 10}, {"release", 150}, {"makeup", 5}}},
                          {"echo", {{"time", 180}, {"feedback", 0.163f}, {"mix", 0.13f}, {"tone", 5000}}},
                          {"reverb", {{"size", 0.8f}, {"damping", 0.5f}, {"mix", 0.227f}}}}));
        v.push_back(make("cinema.vilao-sombrio", "Vilão sombrio", C, "skull", "Voz baixa, rouca e ameaçadora, com eco de salão.",
                         {{"pitch", {{"pitch", -7}, {"formant", -5}}},
                          {"distortion", {{"drive", 6}, {"tone", 3500}, {"level", -3}, {"type", 0}}},
                          {"equalizer", {{"low", 5}}},
                          {"echo", {{"time", 240}, {"feedback", 0.195f}, {"mix", 0.098f}, {"tone", 4500}}},
                          {"reverb", {{"size", 0.6f}, {"damping", 0.6f}, {"mix", 0.163f}}}}));
        v.push_back(make("cinema.heroi", "Herói", C, "star", "Voz firme e confiante, com um pouco de brilho.",
                         {{"pitch", {{"pitch", -2}, {"formant", -1}}},
                          {"equalizer", {{"low", 3}, {"mid", 2}, {"high", 2}}},
                          {"compressor", {{"threshold", -22}, {"ratio", 3.5f}, {"attack", 8}, {"release", 120}, {"makeup", 4}}},
                          {"reverb", {{"size", 0.35f}, {"damping", 0.5f}, {"mix", 0.12f}}}}));
        v.push_back(make("cinema.computador-de-bordo", "Computador de bordo", C, "synth",
                         "IA calma e fria de nave espacial.",
                         {{"pitch", {{"pitch", -1}, {"formant", 0}}},
                          {"modulation", {{"type", 0}, {"freq", 30}, {"depth", 0.15f}}},
                          {"equalizer", {{"lowcut", 150}, {"highcut", 6000}}},
                          {"chorus", {{"rate", 0.3f}, {"depth", 1.5f}, {"mix", 0.25f}}},
                          {"echo", {{"time", 35}, {"feedback", 0.2f}, {"mix", 0.15f}, {"tone", 6000}}}}));
        v.push_back(make("cinema.sussurro", "Sussurro misterioso", C, "ghost", "Voz sussurrada, com ar e eco distante.",
                         {{"pitch", {{"pitch", -2}, {"formant", 0}}},
                          {"equalizer", {{"high", 4}, {"lowcut", 200}}},
                          {"compressor", {{"threshold", -34}, {"ratio", 5}, {"attack", 5}, {"release", 100}, {"makeup", 12}}},
                          {"echo", {{"time", 320}, {"feedback", 0.2f}, {"mix", 0.125f}, {"tone", 4000}}},
                          {"reverb", {{"size", 0.7f}, {"damping", 0.6f}, {"mix", 0.175f}}}}));
        v.push_back(make("cinema.documentario", "Documentário", C, "narrator", "Narração calma e grave, estilo natureza/história.",
                         {{"pitch", {{"pitch", -1}, {"formant", -1}}},
                          {"equalizer", {{"low", 3}, {"mid", 1}, {"lowcut", 70}}},
                          {"compressor", {{"threshold", -24}, {"ratio", 3}, {"attack", 10}, {"release", 150}, {"makeup", 4}}},
                          {"reverb", {{"size", 0.25f}, {"damping", 0.6f}, {"mix", 0.1f}}}}));

        // ------------------------------------------------------------ jogos e fantasia
        const char* G = "Jogos";
        v.push_back(make("jogo.orc", "Orc", G, "monster", "Voz bruta e grave de orc.",
                         {{"pitch", {{"pitch", -7}, {"formant", -5}}},
                          {"distortion", {{"drive", 12}, {"tone", 3500}, {"level", -5}, {"type", 0}}},
                          {"equalizer", {{"low", 5}, {"highcut", 5000}}},
                          {"reverb", {{"size", 0.25f}, {"damping", 0.6f}, {"mix", 0.1f}}}}));
        v.push_back(make("jogo.anao", "Anão", G, "male", "Voz grossa e ressonante, de dentro da mina.",
                         {{"pitch", {{"pitch", -4}, {"formant", -3}}},
                          {"equalizer", {{"low", 3}, {"mid", 3}}},
                          {"echo", {{"time", 90}, {"feedback", 0.2f}, {"mix", 0.12f}, {"tone", 4500}}}}));
        v.push_back(make("jogo.elfo", "Elfo", G, "female", "Voz leve, brilhante e etérea.",
                         {{"pitch", {{"pitch", 3}, {"formant", 2}}},
                          {"equalizer", {{"high", 4}, {"lowcut", 150}}},
                          {"chorus", {{"rate", 1.0f}, {"depth", 2}, {"mix", 0.3f}}},
                          {"reverb", {{"size", 0.5f}, {"damping", 0.4f}, {"mix", 0.25f}}}}));
        v.push_back(make("jogo.goblin", "Goblin", G, "creature", "Voz aguda, rouca e tremida de duende.",
                         {{"pitch", {{"pitch", 6}, {"formant", 1}}},
                          {"distortion", {{"drive", 8}, {"tone", 5000}, {"level", -5}, {"type", 0}}},
                          {"modulation", {{"type", 1}, {"freq", 9}, {"depth", 0.25f}}},
                          {"equalizer", {{"mid", 3}}}}));
        v.push_back(make("jogo.robo-de-guerra", "Robô de guerra", G, "robot", "Robô pesado, áspero e metálico.",
                         {{"distortion", {{"drive", 10}, {"tone", 4000}, {"level", -6}, {"type", 1}}},
                          {"modulation", {{"type", 0}, {"freq", 80}, {"depth", 0.6f}}},
                          {"equalizer", {{"lowcut", 150}, {"highcut", 5000}}},
                          {"echo", {{"time", 30}, {"feedback", 0.4f}, {"mix", 0.25f}, {"tone", 5000}}}}));
        v.push_back(make("jogo.soldado-no-radio", "Soldado no rádio", G, "radio", "Comunicação tática: faixa estreita, chiado e compressão.",
                         {{"gate", {{"threshold", -45}, {"attack", 1}, {"release", 80}, {"range", -40}}},
                          {"equalizer", {{"mid", 5}, {"lowcut", 350}, {"highcut", 3000}}},
                          {"distortion", {{"drive", 10}, {"tone", 3500}, {"level", -6}, {"type", 1}}},
                          {"compressor", {{"threshold", -24}, {"ratio", 10}, {"attack", 3}, {"release", 60}, {"makeup", 7}}}}));
        v.push_back(make("jogo.demonio", "Demônio", G, "fire", "Voz infernal grave e rouca, com coro e sala sombria.",
                         {{"pitch", {{"pitch", -9}, {"formant", -6}}},
                          {"distortion", {{"drive", 18}, {"tone", 3500}, {"level", -7}, {"type", 0}}},
                          {"equalizer", {{"high", 2}}},
                          {"chorus", {{"rate", 0.6f}, {"depth", 4}, {"mix", 0.5f}}},
                          {"reverb", {{"size", 0.7f}, {"damping", 0.4f}, {"mix", 0.3f}}}}));
        v.push_back(make("jogo.mago-antigo", "Mago antigo", G, "music", "Voz sábia e antiga, com eco de torre.",
                         {{"pitch", {{"pitch", -2}, {"formant", -1}}},
                          {"equalizer", {{"high", 2}, {"lowcut", 100}}},
                          {"echo", {{"time", 280}, {"feedback", 0.227f}, {"mix", 0.163f}, {"tone", 5000}}},
                          {"reverb", {{"size", 0.8f}, {"damping", 0.4f}, {"mix", 0.227f}}}}));
        v.push_back(make("jogo.fantasma", "Fantasma", G, "ghost", "Voz etérea e ondulante, de outro plano, com eco e reverb grandes.",
                         {{"pitch", {{"pitch", -3}, {"formant", 0}}},
                          {"equalizer", {{"lowcut", 250}}},
                          {"flanger", {{"rate", 0.2f}, {"depth", 0.7f}, {"feedback", 0.5f}, {"mix", 0.5f}}},
                          {"echo", {{"time", 400}, {"feedback", 0.5f}, {"mix", 0.35f}, {"tone", 4000}}},
                          {"reverb", {{"size", 0.9f}, {"damping", 0.3f}, {"mix", 0.5f}}}}));

        // ------------------------------------------------------------ diversão
        const char* D = "Diversão";
        v.push_back(make("diversao.esquilo", "Esquilo", D, "cartoon", "Voz de desenho, bem fina e acelerada.",
                         {{"pitch", {{"pitch", 10}, {"formant", 6}}},
                          {"equalizer", {{"high", 4}, {"lowcut", 250}}}}));
        v.push_back(make("diversao.voz-de-lata", "Voz de lata", D, "metal", "Fala dentro de uma lata.",
                         {{"distortion", {{"drive", 6}, {"tone", 4500}, {"level", -4}, {"type", 0}}},
                          {"modulation", {{"type", 0}, {"freq", 220}, {"depth", 0.35f}}},
                          {"equalizer", {{"mid", 6}, {"lowcut", 400}, {"highcut", 3500}}}}));
        v.push_back(make("diversao.helio", "Gás hélio", D, "child", "Voz de quem respirou hélio.",
                         {{"pitch", {{"pitch", 6}, {"formant", 8}}},
                          {"equalizer", {{"high", 3}, {"lowcut", 200}}}}));
        v.push_back(make("diversao.tremida", "Voz tremida", D, "wave", "Voz com vibrato forte, de susto ou frio.",
                         {{"modulation", {{"type", 1}, {"freq", 6}, {"depth", 0.5f}}},
                          {"chorus", {{"rate", 0.9f}, {"depth", 2}, {"mix", 0.25f}}}}));
        v.push_back(make("diversao.coro", "Coro de vozes", D, "music", "Sua voz vira várias, num coro.",
                         {{"chorus", {{"rate", 0.7f}, {"depth", 8}, {"mix", 0.7f}}},
                          {"reverb", {{"size", 0.5f}, {"damping", 0.4f}, {"mix", 0.25f}}}}));
        v.push_back(make("diversao.robo-fofo", "Robô fofo", D, "robot", "Robozinho simpático e agudo.",
                         {{"pitch", {{"pitch", 4}, {"formant", 2}}},
                          {"modulation", {{"type", 0}, {"freq", 120}, {"depth", 0.3f}}},
                          {"echo", {{"time", 40}, {"feedback", 0.3f}, {"mix", 0.25f}, {"tone", 6000}}}}));

        // ------------------------------------------------------------ ambientes
        const char* A = "Ambientes";
        v.push_back(make("ambiente.banheiro", "Banheiro", A, "water", "Som de azulejo: reflexões rápidas e brilho.",
                         {{"equalizer", {{"high", 2}}},
                          {"echo", {{"time", 28}, {"feedback", 0.5f}, {"mix", 0.3f}, {"tone", 8000}}},
                          {"reverb", {{"size", 0.25f}, {"damping", 0.2f}, {"mix", 0.35f}}}}));
        v.push_back(make("ambiente.catedral", "Catedral", A, "reverb", "Nave enorme: cauda longa e solene.",
                         {{"echo", {{"time", 160}, {"feedback", 0.2f}, {"mix", 0.1f}, {"tone", 5000}}},
                          {"reverb", {{"size", 0.98f}, {"damping", 0.3f}, {"mix", 0.36f}}}}));
        v.push_back(make("ambiente.caverna", "Caverna", A, "echo", "Ecos longos e abafados de caverna.",
                         {{"equalizer", {{"highcut", 6000}}},
                          {"echo", {{"time", 420}, {"feedback", 0.275f}, {"mix", 0.2f}, {"tone", 3500}}},
                          {"reverb", {{"size", 0.9f}, {"damping", 0.5f}, {"mix", 0.2f}}}}));
        v.push_back(make("ambiente.estadio", "Estádio", A, "megaphone", "Voz de alto-falante em arena aberta.",
                         {{"equalizer", {{"mid", 2}, {"lowcut", 150}}},
                          {"echo", {{"time", 520}, {"feedback", 0.195f}, {"mix", 0.195f}, {"tone", 3500}}},
                          {"reverb", {{"size", 0.95f}, {"damping", 0.35f}, {"mix", 0.195f}}}}));
        v.push_back(make("ambiente.corredor", "Corredor", A, "echo", "Repetições rápidas, como num corredor de concreto.",
                         {{"echo", {{"time", 60}, {"feedback", 0.48f}, {"mix", 0.28f}, {"tone", 4000}}},
                          {"reverb", {{"size", 0.4f}, {"damping", 0.5f}, {"mix", 0.16f}}}}));
        v.push_back(make("ambiente.quarto", "Quarto pequeno", A, "reverb", "Sala pequena e aconchegante.",
                         {{"equalizer", {{"low", 1}}},
                          {"reverb", {{"size", 0.15f}, {"damping", 0.7f}, {"mix", 0.25f}}}}));
        v.push_back(make("ambiente.garagem", "Garagem", A, "echo", "Eco curto e duro de garagem.",
                         {{"echo", {{"time", 90}, {"feedback", 0.4f}, {"mix", 0.3f}, {"tone", 5000}}},
                          {"reverb", {{"size", 0.5f}, {"damping", 0.3f}, {"mix", 0.3f}}}}));

        // ------------------------------------------------------------ retrô
        const char* R = "Retrô";
        v.push_back(make("retro.radio-am", "Rádio AM", R, "radio", "Rádio de pilha antigo: faixa estreita e chiado.",
                         {{"distortion", {{"drive", 5}, {"tone", 3500}, {"level", -3}, {"type", 0}}},
                          {"modulation", {{"type", 1}, {"freq", 0.3f}, {"depth", 0.15f}}},
                          {"equalizer", {{"mid", 3}, {"lowcut", 300}, {"highcut", 3000}}},
                          {"compressor", {{"threshold", -24}, {"ratio", 5}, {"attack", 5}, {"release", 100}, {"makeup", 5}}}}));
        v.push_back(make("retro.gramofone", "Gramofone", R, "tape", "Disco de cera: abafado e com oscilação de rotação.",
                         {{"distortion", {{"drive", 10}, {"tone", 3000}, {"level", -6}, {"type", 0}}},
                          {"equalizer", {{"mid", 5}, {"lowcut", 500}, {"highcut", 3000}}},
                          {"chorus", {{"rate", 0.4f}, {"depth", 3}, {"mix", 0.35f}}}}));
        v.push_back(make("retro.tv-antiga", "TV antiga", R, "tape", "Som de tevê de tubo, com zumbido leve.",
                         {{"distortion", {{"drive", 4}, {"tone", 4500}, {"level", -2}, {"type", 0}}},
                          {"modulation", {{"type", 0}, {"freq", 50}, {"depth", 0.1f}}},
                          {"equalizer", {{"lowcut", 200}, {"highcut", 5000}}}}));
        v.push_back(make("retro.walkie-talkie", "Walkie-talkie", R, "radio", "Rádio de brinquedo: estreito e estourado.",
                         {{"equalizer", {{"mid", 6}, {"lowcut", 450}, {"highcut", 2800}}},
                          {"distortion", {{"drive", 14}, {"tone", 3500}, {"level", -7}, {"type", 1}}},
                          {"compressor", {{"threshold", -22}, {"ratio", 12}, {"attack", 2}, {"release", 60}, {"makeup", 7}}}}));
        v.push_back(make("retro.interfone", "Interfone", R, "phone", "Voz de porteiro eletrônico.",
                         {{"distortion", {{"drive", 8}, {"tone", 3500}, {"level", -5}, {"type", 0}}},
                          {"equalizer", {{"mid", 5}, {"lowcut", 350}, {"highcut", 3200}}},
                          {"echo", {{"time", 22}, {"feedback", 0.3f}, {"mix", 0.2f}, {"tone", 4000}}}}));

        // ------------------------------------------------------------ clássicos (medidos no Clownfish 2.15, 03/12/2026)
        // Cada um reproduz o resultado sonoro medido de uma voz/efeito do Clownfish com a mesma frase de teste (docs/testes.md):
        // os de tom e o robô batem com 0-1 dB de diferença de espectro; os de eco batem em tempo e nível dos ecos;
        // "aprox." = só o tom/timbre médio (o original também exagera a entonação, que o app ainda não faz).
        const char* K = "Clássicos";
        v.push_back(make("classico.tom-menos-3", "Tom −3 (masculino)", K, "male", "Voz 3 semitons mais grave, timbre acompanha o tom.",
                         {{"pitch", {{"pitch", -3}, {"formant", -3}}}}));
        v.push_back(make("classico.tom-mais-4", "Tom +4 (feminino)", K, "female", "Voz 4 semitons mais aguda, timbre acompanha o tom.",
                         {{"pitch", {{"pitch", 4}, {"formant", 4}}}}));
        v.push_back(make("classico.tom-mais-8", "Tom +8 (hélio)", K, "child", "Voz 8 semitons mais aguda.",
                         {{"pitch", {{"pitch", 8}, {"formant", 8}}}}));
        v.push_back(make("classico.tom-mais-12", "Tom +12 (bebê)", K, "child", "Voz uma oitava acima.",
                         {{"pitch", {{"pitch", 12}, {"formant", 12}}}}));
        v.push_back(make("classico.robo-25", "Robô (anel 25 Hz)", K, "robot", "Modulação em anel de 25 Hz: voz de robô.",
                         {{"modulation", {{"type", 0}, {"freq", 25}, {"depth", 1}}}}));
        v.push_back(make("classico.salao", "Eco de salão", K, "echo", "Uma repetição curta, 62 ms depois, na metade do volume.",
                         {{"echo", {{"time", 62.5f}, {"feedback", 0}, {"mix", 0.5f}, {"tone", 20000}}}}));
        v.push_back(make("classico.caverna", "Eco de caverna", K, "echo", "Uma repetição 250 ms depois, bem mais baixa.",
                         {{"echo", {{"time", 250}, {"feedback", 0}, {"mix", 0.25f}, {"tone", 20000}}}}));
        v.push_back(make("classico.fantasma", "Eco de fantasma", K, "ghost", "Uma repetição 500 ms depois, na metade do volume.",
                         {{"echo", {{"time", 500}, {"feedback", 0}, {"mix", 0.5f}, {"tone", 20000}}}}));
        v.push_back(make("classico.eco-longo", "Eco longo", K, "echo", "Repete a cada 250 ms e some devagar.",
                         {{"echo", {{"time", 250}, {"feedback", 0.7f}, {"mix", 0.5f}, {"tone", 20000}}}}));
        v.push_back(make("classico.eco-forte", "Eco forte", K, "megaphone", "Repetições a cada 250 ms quase tão altas quanto a voz, com brilho.",
                         {{"echo", {{"time", 250}, {"feedback", 0.7f}, {"mix", 1.0f}, {"tone", 20000}}},
                          {"equalizer", {{"low", -6}, {"high", 12}}}}));
        v.push_back(make("classico.voz-dobrada", "Voz dobrada (coro curto)", K, "music", "Cópia quase colada (2,5 ms): timbre mais cheio.",
                         {{"echo", {{"time", 2.5f}, {"feedback", 0}, {"mix", 0.3f}, {"tone", 20000}}}}));
        v.push_back(make("classico.clone", "Clone", K, "music", "Cópia da voz 125 ms depois, no mesmo volume.",
                         {{"echo", {{"time", 125}, {"feedback", 0}, {"mix", 1.0f}, {"tone", 20000}}}}));
        v.push_back(make("classico.radio-velho", "Rádio velho", K, "radio", "Voz estourada, de rádio antigo.",
                         {{"distortion", {{"drive", 10}, {"tone", 12000}, {"level", -6}, {"type", 1}}}}));
        v.push_back(make("classico.mutacao", "Mutação (aprox.)", K, "wave", "Tom +4,6 semitons (aproximação: sem a oscilação de entonação).",
                         {{"pitch", {{"pitch", 4.6f}, {"formant", 4.6f}}}}));
        v.push_back(make("classico.mutacao-rapida", "Mutação rápida (aprox.)", K, "wave", "Tom +4,9 semitons (aproximação).",
                         {{"pitch", {{"pitch", 4.9f}, {"formant", 4.9f}}}}));
        v.push_back(make("classico.mutacao-lenta", "Mutação lenta (aprox.)", K, "wave", "Tom +10,4 semitons (aproximação).",
                         {{"pitch", {{"pitch", 10.4f}, {"formant", 10.4f}}}}));
        v.push_back(make("classico.atari", "Atari (aprox.)", K, "synth", "Tom +3,4 semitons (aproximação: sem a oscilação de entonação).",
                         {{"pitch", {{"pitch", 3.4f}, {"formant", 3.4f}}}}));
        v.push_back(make("classico.mulher-185", "Mulher (1,85)", K, "female", "Tom +1,85 semitons: o ajuste de voz feminina do Clownfish (Custom pitch 1,85).",
                         {{"pitch", {{"pitch", 1.85f}, {"formant", 1.85f}}}}));
        v.push_back(make("classico.mulher-185-salao", "Mulher (1,85) + Salão", K, "female", "Tom +1,85 com eco de salão.",
                         {{"pitch", {{"pitch", 1.85f}, {"formant", 1.85f}}},
                          {"echo", {{"time", 62.5f}, {"feedback", 0}, {"mix", 0.5f}, {"tone", 20000}}}}));
        v.push_back(make("classico.mulher-185-coro", "Mulher (1,85) + Coro", K, "female", "Tom +1,85 com a dobra curta do Coro.",
                         {{"pitch", {{"pitch", 1.85f}, {"formant", 1.85f}}},
                          {"echo", {{"time", 2.5f}, {"feedback", 0}, {"mix", 0.3f}, {"tone", 20000}}}}));
        v.push_back(make("classico.grossa-45", "Voz grossa (−4,5)", K, "male", "Tom −4,5 semitons: o ajuste de voz grossa do Clownfish (Custom pitch −4,5).",
                         {{"pitch", {{"pitch", -4.5f}, {"formant", -4.5f}}}}));
        v.push_back(make("classico.grossa-45-salao", "Voz grossa (−4,5) + Salão", K, "male", "Tom −4,5 com eco de salão.",
                         {{"pitch", {{"pitch", -4.5f}, {"formant", -4.5f}}},
                          {"echo", {{"time", 62.5f}, {"feedback", 0}, {"mix", 0.5f}, {"tone", 20000}}}}));
        v.push_back(make("classico.grossa-45-coro", "Voz grossa (−4,5) + Coro", K, "male", "Tom −4,5 com a dobra curta do Coro.",
                         {{"pitch", {{"pitch", -4.5f}, {"formant", -4.5f}}},
                          {"echo", {{"time", 2.5f}, {"feedback", 0}, {"mix", 0.3f}, {"tone", 20000}}}}));

        // Nivelamento: ganho final (efeito Volume no fim da cadeia) que deixa cada preset com o mesmo volume médio (RMS)
        // da voz de entrada, medido com duas vogais sintéticas (125 e 210 Hz). Gerado por `vc_tests "[.medicao]"`
        // (veja docs/decisoes.md); é uma aproximação, não substitui ouvir.
        static const std::pair<const char*, float> kTrimDb[] = {
            {"factory.voz.masculina-grave", -1.50f},
            {"factory.voz.masculina-profunda", -3.00f},
            {"factory.voz.masculina-aguda", 0.73f},
            {"factory.voz.feminina", -0.50f},
            {"factory.voz.infantil", 0.50f},
            {"factory.voz.robotica", 4.50f},
            {"factory.voz.alienigena", 7.82f},
            {"factory.voz.monstro", -8.06f},
            {"factory.voz.gigante", -6.13f},
            {"factory.voz.desenho", 5.50f},
            {"factory.voz.sintetica", 7.00f},
            {"factory.voz.distorcida", -6.71f},
            {"factory.efeito.radio-comunicador", -1.00f},
            {"factory.efeito.megafone", -2.73f},
            {"factory.efeito.telefone", 1.00f},
            {"factory.efeito.reverberacao", 1.59f},
            {"factory.efeito.distorcao", -8.77f},
            {"factory.efeito.subaquatica", 4.23f},
            {"factory.efeito.espacial", 9.22f},
            {"factory.efeito.metalica", 6.74f},
            {"factory.efeito.criatura", 0.75f},
            {"factory.efeito.transmissao-antiga", 1.00f},
            {"factory.efeito.terror", 6.82f},
            {"factory.voz.idoso", 3.65f},
            {"factory.voz.idosa", 2.50f},
            {"factory.voz.adolescente", -0.50f},
            {"factory.voz.feminina-grave", -1.26f},
            {"factory.stream.podcast-claro", -2.00f},
            {"factory.stream.streamer-energetico", -3.50f},
            {"factory.stream.locutor-fm", -0.50f},
            {"factory.stream.asmr", -0.50f},
            {"factory.stream.reuniao-limpa", -1.00f},
            {"factory.stream.comercial", -1.29f},
            {"factory.cinema.trailer-epico", -0.09f},
            {"factory.cinema.vilao-sombrio", -5.18f},
            {"factory.cinema.heroi", -1.45f},
            {"factory.cinema.computador-de-bordo", 6.00f},
            {"factory.cinema.sussurro", 2.48f},
            {"factory.cinema.documentario", 0.07f},
            {"factory.jogo.orc", -8.72f},
            {"factory.jogo.anao", -2.03f},
            {"factory.jogo.elfo", 7.61f},
            {"factory.jogo.goblin", 1.00f},
            {"factory.jogo.robo-de-guerra", 2.00f},
            {"factory.jogo.soldado-no-radio", -2.00f},
            {"factory.jogo.demonio", -1.01f},
            {"factory.jogo.mago-antigo", 0.69f},
            {"factory.jogo.fantasma", -1.38f},
            {"factory.diversao.esquilo", 4.19f},
            {"factory.diversao.voz-de-lata", 4.00f},
            {"factory.diversao.helio", 2.10f},
            {"factory.diversao.tremida", 4.50f},
            {"factory.diversao.coro", 7.77f},
            {"factory.diversao.robo-fofo", 5.00f},
            {"factory.ambiente.banheiro", 2.28f},
            {"factory.ambiente.catedral", 1.34f},
            {"factory.ambiente.caverna", 1.53f},
            {"factory.ambiente.estadio", 1.25f},
            {"factory.ambiente.corredor", 1.50f},
            {"factory.ambiente.quarto", 1.50f},
            {"factory.ambiente.garagem", 1.50f},
            {"factory.retro.gramofone", 4.50f},
            {"factory.retro.tv-antiga", 2.00f},
            {"factory.retro.walkie-talkie", -3.77f},
            {"factory.retro.interfone", 0.50f},
            {"factory.classico.robo-25", 3.01f},
            {"factory.classico.salao", -1.65f},
            {"factory.classico.caverna", 0.47f},
            {"factory.classico.fantasma", -1.11f},
            {"factory.classico.eco-longo", -1.24f},
            {"factory.classico.eco-forte", -3.11f},
            {"factory.classico.voz-dobrada", 0.72f},
            {"factory.classico.clone", -1.55f},
            {"factory.classico.radio-velho", -4.00f},
            {"factory.classico.mulher-185-salao", -0.19f},
            {"factory.classico.mulher-185-coro", 0.89f},
            {"factory.classico.grossa-45-salao", -1.86f},
            {"factory.classico.tom-mais-4", 0.24f},
            {"factory.classico.tom-mais-8", 0.27f},
            {"factory.classico.tom-mais-12", 0.26f},
            {"factory.classico.mutacao-rapida", 0.26f},
            {"factory.classico.mutacao-lenta", 0.32f},
            {"factory.classico.atari", 0.28f},
            {"factory.classico.mulher-185", 0.21f}};
        for (auto& p : v)
            for (const auto& t : kTrimDb)
                if (p.id == t.first) {
                    EffectState e;
                    e.effect = "volume";
                    e.enabled = true;
                    e.params = {{"gain", t.second}};
                    p.effects.push_back(std::move(e));
                }
        return v;
    }();
    return list;
}

} // namespace vc
