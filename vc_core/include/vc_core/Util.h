#pragma once
// Utilidades sem JUCE: resultado de operação, caminhos UTF-8, nomes seguros, data/ID, escrita atômica.
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace vc {

struct Status {
    bool ok = true;
    std::string message; // em português, pronta para mostrar ao usuário
    static Status success() { return {}; }
    static Status fail(std::string m) { return {false, std::move(m)}; }
    explicit operator bool() const noexcept { return ok; }
};

std::filesystem::path pathFromUtf8(std::string_view s);
std::string pathToUtf8(const std::filesystem::path& p);

// Minúsculas e sem acento (latim), para busca: "Reverberação" -> "reverberacao".
std::string foldForSearch(std::string_view utf8);

// Torna um texto aceitável como nome de arquivo/pasta no Windows (troca <>:"/\|?* por _, tira espaço e ponto no fim,
// evita CON/NUL/COM1..., limita a 100 bytes sem cortar caractere UTF-8 ao meio).
std::string sanitizeName(std::string_view name);

// Nome de pasta do usuário: já é seguro, não começa com ponto e não colide com pastas do sistema ("icons").
bool isValidFolderName(std::string_view name);

// Caminho relativo com '/', sem "..", sem "." , sem raiz/unidade, sem '\', sem caracteres de controle ou ':'.
bool isSafeRelativePath(std::string_view rel);

std::string nowIsoUtc();    // 2026-12-02T21:30:00Z
std::string compactStamp(); // 20261202-213000-123 (para nomes de backup)
std::string generateId();   // UUID v4

std::optional<std::string> readFile(const std::filesystem::path& p, std::size_t maxBytes);
// Escreve em arquivo temporário e troca: nunca deixa um arquivo pela metade.
Status writeFileAtomic(const std::filesystem::path& p, std::string_view data);

// Hash de conteúdo (FNV-1a 64 bits) em 16 dígitos hex; nome de ícones importados.
std::string contentHash(std::string_view data);

} // namespace vc
