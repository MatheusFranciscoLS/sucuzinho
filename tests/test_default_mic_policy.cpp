#include <catch2/catch_test_macros.hpp>
#include <vc_core/DefaultMicPolicy.h>

using vc::DefaultMicAction;
using vc::DefaultMicState;
using vc::decideDefaultMic;

namespace {
DefaultMicState ready() {
    DefaultMicState s;
    s.enabled = true;
    s.engineRunning = true;
    s.routeToCable = true;
    s.inputIsNotCable = true;
    s.cableOutputPresent = true;
    s.applied = false;
    s.defaultIsCable = false;
    return s;
}
} // namespace

TEST_CASE("DefaultMicPolicy: tudo pronto aplica o cabo como microfone padrao") {
    REQUIRE(decideDefaultMic(ready()) == DefaultMicAction::Apply);
}

TEST_CASE("DefaultMicPolicy: recurso desligado nunca aplica") {
    auto s = ready();
    s.enabled = false;
    REQUIRE(decideDefaultMic(s) == DefaultMicAction::None);
}

TEST_CASE("DefaultMicPolicy: sem motor rodando, sem cabo ou entrada no proprio cabo nao aplica") {
    for (int i = 0; i < 4; ++i) {
        auto s = ready();
        if (i == 0) s.engineRunning = false;
        if (i == 1) s.routeToCable = false;
        if (i == 2) s.inputIsNotCable = false; // microfone do Sucuzinho seria o proprio cabo: faria laco
        if (i == 3) s.cableOutputPresent = false;
        REQUIRE(decideDefaultMic(s) == DefaultMicAction::None);
    }
}

TEST_CASE("DefaultMicPolicy: aplicado e tudo certo nao faz nada") {
    auto s = ready();
    s.applied = true;
    s.defaultIsCable = true;
    REQUIRE(decideDefaultMic(s) == DefaultMicAction::None);
}

TEST_CASE("DefaultMicPolicy: aplicado e o motor parou devolve o microfone original") {
    auto s = ready();
    s.applied = true;
    s.defaultIsCable = true;
    s.engineRunning = false;
    REQUIRE(decideDefaultMic(s) == DefaultMicAction::Restore);
}

TEST_CASE("DefaultMicPolicy: aplicado e o recurso foi desligado devolve o original") {
    auto s = ready();
    s.applied = true;
    s.defaultIsCable = true;
    s.enabled = false;
    REQUIRE(decideDefaultMic(s) == DefaultMicAction::Restore);
}

TEST_CASE("DefaultMicPolicy: o usuario trocou o padrao sozinho: esquece, nao briga") {
    auto s = ready();
    s.applied = true;
    s.defaultIsCable = false; // alguem escolheu outro microfone padrao
    REQUIRE(decideDefaultMic(s) == DefaultMicAction::Forget);
    s.engineRunning = false;  // mesmo parado, nao devolve por cima da escolha do usuario
    REQUIRE(decideDefaultMic(s) == DefaultMicAction::Forget);
}

TEST_CASE("DefaultMicPolicy: ja e o cabo mas nao foi o app que pos: nao mexe") {
    auto s = ready();
    s.applied = false;
    s.defaultIsCable = true; // o usuario ja deixou o cabo como padrao antes
    REQUIRE(decideDefaultMic(s) == DefaultMicAction::None);
}
