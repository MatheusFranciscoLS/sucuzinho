#pragma once
// Gravação editável (modelo puro, sem JUCE e sem dispositivo): áudio mono em memória, edições com desfazer/refazer,
// marcadores coloridos (16 categorias) e projeto em arquivo. A interface só desenha e chama estas funções.
//
// Toda edição é uma só operação "trocar o trecho [pos, pos+removido) por outro": apagar, colar, silenciar, fade,
// ganho... Assim o desfazer guarda só o trecho mexido, não a gravação inteira (importante em gravações longas).
#include <vc_core/Util.h>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace vc {

// ---- categorias de marcação ---------------------------------------------------------------------------------
inline constexpr int kMarkerCategoryCount = 16;
struct MarkerCategory {
    const char* name;        // nome mostrado (o mesmo da legenda do dono)
    std::uint32_t rgb;       // 0xRRGGBB
};
const MarkerCategory& markerCategory(int index); // índice fora da faixa vira 15 ("Queda / Pouso / Outros")
// Nome curto (UTF-8) para botões e atalhos; o nome completo continua sendo o que vai para arquivos e listas.
const char* markerShortName(int index);
// Nome da cor de marcador do DaVinci Resolve na mesma ordem das 16 categorias ("Blue", "Cyan", ..., "Cream").
const char* markerResolveColor(int index);

// ---- marcador (ponto se start == end, região se end > start); posições em amostras ---------------------------
struct Label {
    std::int64_t start = 0, end = 0;
    int category = 15;
    std::string text; // UTF-8, livre
    // Take = uma voz gravada (um Gravar/Parar). É um trecho numerado 1..N pela ordem; o número (text) é refeito sozinho
    // sempre que a ordem muda. Não é marcador: fica fora da lista de marcadores, do .txt e da exportação por marcador.
    bool take = false;
    // Só para takes: nome dado pelo usuário (opcional) e identificador permanente, que não muda quando a ordem muda.
    std::string name;
    int id = 0;
    bool operator==(const Label&) const = default;
};

class Recording {
public:
    explicit Recording(double sampleRate = 48000.0) : sr_(sampleRate) {}

    // ---- conteúdo -----------------------------------------------------------------------------------------
    double sampleRate() const noexcept { return sr_; }
    std::int64_t frames() const noexcept { return static_cast<std::int64_t>(a_.size()); }
    double seconds() const noexcept { return sr_ > 0 ? static_cast<double>(a_.size()) / sr_ : 0.0; }
    const std::vector<float>& samples() const noexcept { return a_; }
    const std::vector<Label>& labels() const noexcept { return labels_; }

    // Troca tudo (abrir arquivo, novo): zera histórico e marcadores; fica "limpo" (não modificado).
    void reset(std::vector<float> samples, double sampleRate, std::vector<Label> labels = {});

    // Gravação ao vivo: acrescenta no fim SEM entrar no desfazer (não é edição). Só deve ser usado enquanto grava.
    void append(const float* x, std::int64_t n);

    // ---- edição (índices em amostras; intervalos [a,b) são ajustados para caber; nada acontece se vazio) -----
    // Devolvem false quando não houve mudança.
    bool deleteRange(std::int64_t a, std::int64_t b);                 // apaga e junta (marcadores acompanham)
    bool trimTo(std::int64_t a, std::int64_t b);                      // mantém só [a,b)
    bool silenceRange(std::int64_t a, std::int64_t b);                // zera o trecho
    bool insertSilence(std::int64_t at, std::int64_t n);
    bool paste(std::int64_t at, const std::vector<float>& clip);      // insere (não sobrescreve)
    bool fadeIn(std::int64_t a, std::int64_t b);
    bool fadeOut(std::int64_t a, std::int64_t b);
    bool amplify(std::int64_t a, std::int64_t b, float gainDb);
    // Rampa de volume: o ganho vai de fromDb (no início do trecho) a toDb (no fim), de forma linear em dB.
    bool gainRamp(std::int64_t a, std::int64_t b, float fromDb, float toDb);
    bool normalize(std::int64_t a, std::int64_t b, float peakDb = -1.0f); // pico do trecho vai a peakDb
    bool reverse(std::int64_t a, std::int64_t b);
    // Troca o trecho [a,b) por `with` (qualquer tamanho): usado para "aplicar efeito na seleção".
    bool replaceRange(std::int64_t a, std::int64_t b, std::vector<float> with);
    std::vector<float> copyRange(std::int64_t a, std::int64_t b) const;

    // ---- marcadores (também entram no desfazer) -----------------------------------------------------------
    // Retorna o índice do novo marcador. Posições são ajustadas ao tamanho; a lista fica ordenada por start.
    int addLabel(std::int64_t start, std::int64_t end, int category, std::string text = {});
    // Vários de uma vez (importar lista de marcadores): um só passo de desfazer. Devolve quantos entraram.
    int addLabels(const std::vector<Label>& list);
    bool removeLabel(int index);
    bool updateLabel(int index, const Label& l);
    int labelAt(std::int64_t frame) const; // marcador cujo trecho contém o ponto (ponto: ±tolerância não aplicada); -1 se nenhum

    // ---- takes (vozes gravadas em sequência) --------------------------------------------------------------
    // Fluxo: s = beginTake(); append(...) enquanto grava; endTake(s). O take vai de s até o fim atual.
    std::int64_t beginTake() const noexcept { return frames(); }
    // Fecha o take [start, fim). Devolve o índice 0-based entre os takes, ou -1 se não gravou nada.
    // Gravar entra no desfazer: desfazer tira a voz gravada (e refazer devolve o áudio).
    int endTake(std::int64_t start);
    int takeCount() const noexcept;
    std::vector<Label> takes() const; // só os takes, em ordem
    // Define o marcador DA VOZ que contém `frame`: sempre um ponto no início dela, um só por voz. Já existindo, troca a
    // categoria e mantém o texto. Devolve o índice do marcador, ou -1 se `frame` está fora das vozes ou a categoria já é essa.
    int setTakeMarker(std::int64_t frame, int category);
    // Início do take que contém o ponto (o fim exato pertence ao último take); -1 se o ponto está fora de todos.
    std::int64_t takeStartAt(std::int64_t frame) const;
    // Troca o take `from` de lugar para a posição `to` (índices 0-based entre os takes): áudio e marcadores
    // andam juntos, os números são refeitos sozinhos. Uma só operação de desfazer.
    bool moveTake(int from, int to);
    // Divide a voz que contém `frame` em duas (o áudio não muda). O nome fica na primeira metade; a segunda ganha novo
    // identificador. false se `frame` está no começo, no fim ou fora de qualquer voz. Entra no desfazer.
    bool splitTake(std::int64_t frame);
    // Dá um nome à voz (vazio tira o nome). Entra no desfazer.
    bool renameTake(int index, const std::string& name);
    // Troca o áudio da voz `index` por outro de qualquer tamanho, mantendo número, nome e identificador. As vozes seguintes
    // avançam ou recuam; marcadores dentro da voz ficam onde estavam, no máximo até o novo fim. Uma só operação de desfazer.
    bool replaceTake(int index, std::vector<float> with);
    // Apaga vários trechos de uma vez (ordenados, sem se sobrepor): um só passo de desfazer; marcadores acompanham.
    bool deleteRanges(std::vector<std::pair<std::int64_t, std::int64_t>> ranges);

    // ---- desfazer / refazer -------------------------------------------------------------------------------
    // Posição no histórico (quantos passos já aplicados): serve para saber se o último passo ainda é o mesmo.
    std::size_t historyPosition() const noexcept { return cursor_; }
    bool canUndo() const noexcept { return cursor_ > 0; }
    bool canRedo() const noexcept { return cursor_ < history_.size(); }
    bool undo();
    bool redo();
    // Sujo = há mudança desde o último markSaved()/reset().
    // Esquece o histórico (o estado atual vira o ponto de partida do desfazer). Usado para montar cenários em testes.
    void clearHistory() noexcept;
    bool modified() const noexcept { return cursor_ != savedCursor_; }
    void markSaved() noexcept { savedCursor_ = cursor_; }
    void markUnsaved() noexcept { savedCursor_ = static_cast<std::size_t>(-1); } // ex.: gravação recuperada

    // ---- forma de onda ------------------------------------------------------------------------------------
    // Mínimo e máximo do intervalo [from,to) (rápido: usa resumo de blocos). Vazio devolve 0,0.
    void minMax(std::int64_t from, std::int64_t to, float& mn, float& mx) const;

private:
    struct Step {
        bool appended = false; // gravação ao vivo: o áudio já estava no fim; só vai para "inserted" quando desfeita
        std::int64_t pos = 0;
        std::vector<float> removed, inserted;
        std::vector<Label> labelsBefore, labelsAfter;
    };
    // posição nova de um ponto de marcador: (ponto, ehFim) -> ponto; usado quando um trecho troca de lugar
    using LabelMap = std::function<std::int64_t(std::int64_t, bool)>;
    bool apply(std::int64_t pos, std::int64_t removedLen, std::vector<float> with, const LabelMap* map = nullptr,
               const std::vector<std::pair<std::int64_t, std::int64_t>>* drop = nullptr); // operação central
    // Tira os marcadores das vozes que somem por inteiro dentro de `zones` (trechos apagados).
    void dropMarkersOfDeletedVoices(const std::vector<std::pair<std::int64_t, std::int64_t>>& zones, const std::vector<Label>& takesBefore);
    void normalizeTakes(); // tira takes vazios e refaz a numeração pela ordem
    void pushLabelsOnly(std::vector<Label> before);
    void clampRange(std::int64_t& a, std::int64_t& b) const;
    void shiftLabels(std::int64_t pos, std::int64_t removedLen, std::int64_t newLen);
    void sortLabels();
    void invalidatePeaks(std::int64_t fromFrame) const;

    static constexpr std::int64_t kBlock = 256;
    static constexpr std::size_t kMaxHistory = 200;

    double sr_;
    std::vector<float> a_;
    std::vector<Label> labels_;
    std::vector<Step> history_;
    std::size_t cursor_ = 0, savedCursor_ = 0; // savedCursor_ = SIZE_MAX se o ponto salvo saiu do histórico
    mutable std::vector<std::pair<float, float>> blocks_;
    mutable std::size_t validBlocks_ = 0;
};

// ---- marcadores em texto no formato do Audacity ("início<TAB>fim<TAB>texto", segundos) -----------------------
// O texto sai como "<categoria>" ou "<categoria>: <texto>"; na leitura, o prefixo é reconhecido pelo nome.
std::string labelsToAudacityText(const std::vector<Label>& labels, double sampleRate);
// Lê o mesmo formato (também arquivos do próprio Audacity: sem categoria vira "Queda / Pouso / Outros").
std::vector<Label> labelsFromAudacityText(std::string_view text, double sampleRate, std::int64_t maxFrames);

// ---- projeto (.sucuzinho): áudio em 32 bits flutuante sem perda + marcadores ---------------------------------
inline constexpr const char* kProjectExtension = ".sucuzinho";
Status saveProject(const std::filesystem::path& file, const Recording& rec);
Status loadProject(const std::filesystem::path& file, Recording& out);

// Divisão por marcadores: devolve (nome sugerido, trecho) de cada marcador de região (end > start).
struct LabelSlice {
    std::string name; // "01 Fire Power - texto" já sem caracteres inválidos em arquivo
    std::int64_t start, end;
};
std::vector<LabelSlice> labelSlices(const std::vector<Label>& labels);
// Um trecho por take, nomeado pelo número ("1", "2"… ou "01"… quando passa de 9 takes).
std::vector<LabelSlice> takeSlices(const std::vector<Label>& labels);

} // namespace vc
