#pragma once
// Detecta um dispositivo de áudio "aberto, mas mudo": o contador de blocos processados deixa de avançar.
// Acontece, por exemplo, quando o serviço de áudio do Windows é reiniciado e o dispositivo antigo some sem
// avisar. Sem JUCE e sem alocação; é lido a cada tick do timer do motor.
namespace vc {

class StallDetector {
public:
    // limit: quantas leituras iguais seguidas (depois da primeira) contam como parado. Mínimo 1.
    explicit StallDetector(int limit = 2) noexcept : limit_(limit < 1 ? 1 : limit) {}

    // true quando o contador ficou igual por `limit` leituras seguidas.
    bool update(unsigned long long counter) noexcept {
        if (!hasLast_ || counter != last_) {
            last_ = counter;
            hasLast_ = true;
            same_ = 0;
            return false;
        }
        return ++same_ >= limit_;
    }

    // Chamar quando o dispositivo é reaberto: o contador novo começa de outro valor.
    void reset() noexcept {
        hasLast_ = false;
        same_ = 0;
    }

private:
    int limit_;
    int same_ = 0;
    bool hasLast_ = false;
    unsigned long long last_ = 0;
};

} // namespace vc
