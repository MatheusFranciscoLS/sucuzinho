#include <vc_core/DeviceNames.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

TEST_CASE("findDevice: acha o CABLE Input pelo comeco do nome, sem diferenciar maiusculas") {
    std::vector<std::string> outs{"Alto-falantes (Realtek)", "Fones de ouvido (HyperX Cloud III)",
                                  "CABLE Input (VB-Audio Virtual Cable)"};
    REQUIRE(vc::findDevice(outs, vc::kCableInputPrefix) == 2);
    REQUIRE(vc::findDevice(outs, "cable input") == 2);
}

TEST_CASE("findDevice: devolve -1 quando o VB-Cable nao esta instalado") {
    std::vector<std::string> outs{"Alto-falantes (Realtek)"};
    REQUIRE(vc::findDevice(outs, vc::kCableInputPrefix) == -1);
}

TEST_CASE("findDevice: nao confunde CABLE Output com CABLE Input") {
    std::vector<std::string> ins{"CABLE Output (VB-Audio Virtual Cable)"};
    REQUIRE(vc::findDevice(ins, vc::kCableInputPrefix) == -1);
    REQUIRE(vc::findDevice(ins, vc::kCableOutputPrefix) == 0);
}

TEST_CASE("pickInputDevice: prefere o salvo, senao o primeiro que nao e o CABLE Output") {
    std::vector<std::string> ins{"CABLE Output (VB-Audio Virtual Cable)", "Microfone (HyperX Cloud III)"};
    REQUIRE(vc::pickInputDevice(ins, "Microfone (HyperX Cloud III)") == 1);
    REQUIRE(vc::pickInputDevice(ins, "Microfone que sumiu") == 1);
    REQUIRE(vc::pickInputDevice(ins, "") == 1);
    std::vector<std::string> soCabo{"CABLE Output (VB-Audio Virtual Cable)"};
    REQUIRE(vc::pickInputDevice(soCabo, "") == -1);
}
