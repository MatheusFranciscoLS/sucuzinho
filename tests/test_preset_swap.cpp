#include <vc_core/PresetSwap.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

namespace {
const auto all = [](const std::string&) { return true; };
}

TEST_CASE("swapTarget: volta ao preset usado logo antes do atual") {
    const std::vector<std::string> recent{"b", "a", "c"};
    REQUIRE(vc::swapTarget(recent, "b", all) == "a");
}

TEST_CASE("swapTarget: apertar de novo volta ao primeiro (alterna entre dois)") {
    // depois de aplicar "a", a lista recente vira a, b, c: o alvo seguinte é "b"
    const std::vector<std::string> recent{"a", "b", "c"};
    REQUIRE(vc::swapTarget(recent, "a", all) == "b");
}

TEST_CASE("swapTarget: sem historico nao ha alvo") {
    REQUIRE(vc::swapTarget({}, "a", all).empty());
    REQUIRE(vc::swapTarget({"a"}, "a", all).empty());
}

TEST_CASE("swapTarget: ignora preset apagado") {
    const std::vector<std::string> recent{"b", "gone", "a"};
    const auto exists = [](const std::string& id) { return id != "gone"; };
    REQUIRE(vc::swapTarget(recent, "b", exists) == "a");
}

TEST_CASE("swapTarget: preset atual fora da lista (salvo como novo) usa o mais recente") {
    const std::vector<std::string> recent{"x", "y"};
    REQUIRE(vc::swapTarget(recent, "novo", all) == "x");
    REQUIRE(vc::swapTarget(recent, "", all) == "x");
}
