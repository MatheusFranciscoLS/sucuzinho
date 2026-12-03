#include "dsp_test_utils.h"

#include <vc_dsp/MonitorBuffer.h>

#include <algorithm>
#include <cmath>

// Simula dois relógios diferentes: o motor escreve a 48000 Hz e o fone lê a 48000 Hz * (1 + ppm).
static void simulate(double dstPpm, double seconds, double& maxFillErr, int& silentAfterPrime) {
    vc::MonitorBuffer mb;
    const double src = 48000.0, dst = 48000.0 * (1.0 + dstPpm);
    const double target = 600.0;
    const int wb = 480, rb = 441;
    double tw = 0, tr = 0, phase = 0;
    std::vector<float> in(wb), out(rb);
    bool primedOnce = false;
    maxFillErr = 0;
    silentAfterPrime = 0;
    long long nw = 0;
    while (tw < seconds) {
        // escreve o próximo bloco do motor quando o relógio dele passa
        if (tw <= tr) {
            for (int i = 0; i < wb; ++i, ++nw)
                in[static_cast<size_t>(i)] = 0.5f * static_cast<float>(std::sin(2.0 * 3.14159265358979 * 440.0 * static_cast<double>(nw) / src));
            mb.write(in.data(), wb);
            tw += wb / src;
        } else {
            mb.read(out.data(), rb, src, dst, target);
            tr += rb / dst;
            const bool silent = std::all_of(out.begin(), out.end(), [](float v) { return v == 0.0f; });
            if (!silent)
                primedOnce = true;
            else if (primedOnce)
                ++silentAfterPrime;
            if (primedOnce && tr > 1.0)
                maxFillErr = std::max(maxFillErr, std::abs(mb.fill() - target));
            phase += 1;
        }
    }
}

TEST_CASE("MonitorBuffer: relogios iguais, entrega sem buracos e perto do enchimento alvo") {
    double err;
    int silent;
    simulate(0.0, 5.0, err, silent);
    REQUIRE(silent == 0);
    REQUIRE(err < 600.0);
}

TEST_CASE("MonitorBuffer: relogios 0,1 % diferentes (fone mais rapido ou mais lento) nao acumulam atraso nem falham") {
    for (double ppm : {0.001, -0.001, 0.004, -0.004}) {
        double err;
        int silent;
        simulate(ppm, 20.0, err, silent);
        INFO("deriva " << ppm);
        REQUIRE(silent == 0);
        REQUIRE(err < 700.0);
    }
}

TEST_CASE("MonitorBuffer: preserva a forma de onda (440 Hz continua 440 Hz, sem estalos)") {
    vc::MonitorBuffer mb;
    const auto x = tu::sine(0.5f, 440.0, 48000);
    for (size_t i = 0; i + 480 <= x.size(); i += 480)
        mb.write(x.data() + i, 480);
    std::vector<float> out(4800);
    mb.read(out.data(), 4800, 48000.0, 48000.0, 600.0);
    // sem saltos: diferença entre amostras vizinhas de uma senoide de 440 Hz a 48 kHz e amp 0,5 é < 0,07
    float maxJump = 0;
    for (size_t i = 1; i < out.size(); ++i)
        maxJump = std::max(maxJump, std::abs(out[i] - out[i - 1]));
    REQUIRE(maxJump < 0.07f);
    REQUIRE(std::abs(out[100]) + std::abs(out[1000]) > 0.0f);
}
