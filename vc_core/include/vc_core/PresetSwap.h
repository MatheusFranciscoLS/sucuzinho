#pragma once
// "Alternar com o preset anterior": escolhe qual preset aplicar a partir da lista de usados recentemente.
#include <functional>
#include <string>
#include <vector>

namespace vc {

// `recent`: ids do mais novo para o mais antigo. Devolve o primeiro id diferente de `current` que ainda existe
// (`exists`); vazio se não há nenhum. Aplicar o resultado põe-no no topo da lista, então apertar de novo volta ao anterior.
std::string swapTarget(const std::vector<std::string>& recent, const std::string& current,
                       const std::function<bool(const std::string&)>& exists);

} // namespace vc
