#include <vc_dsp/RecordBuffer.h>

#include <catch2/catch_test_macros.hpp>

#include <thread>

using vc::RecordBuffer;

TEST_CASE("RecordBuffer: ordem preservada, em pedacos, com virada do anel") {
    RecordBuffer b;
    std::vector<float> in(1000), out(1000);
    std::uint64_t next = 0, expect = 0, lost = 0;
    for (int round = 0; round < 3000; ++round) { // > kSize amostras no total
        for (auto& v : in)
            v = static_cast<float>(next++ % 100000);
        b.write(in.data(), static_cast<int>(in.size()));
        const auto n = b.read(out.data(), out.size(), &lost);
        REQUIRE(n == 1000);
        for (std::size_t i = 0; i < n; ++i)
            REQUIRE(out[i] == static_cast<float>(expect++ % 100000));
    }
    REQUIRE(lost == 0);
    REQUIRE(b.pending() == 0);
}

TEST_CASE("RecordBuffer: leitor lento perde o mais antigo e conta") {
    RecordBuffer b;
    std::vector<float> in(RecordBuffer::kSize / 2, 1.0f), out(4096);
    b.write(in.data(), static_cast<int>(in.size()));
    b.write(in.data(), static_cast<int>(in.size())); // fila inteira sem ler
    std::uint64_t lost = 0;
    const auto n = b.read(out.data(), out.size(), &lost);
    REQUIRE(n == out.size());
    REQUIRE(lost > 0);
}

TEST_CASE("RecordBuffer: clear descarta o pendente; duas threads sem perder amostras") {
    RecordBuffer b;
    std::vector<float> in(500, 2.0f);
    b.write(in.data(), 500);
    b.clear();
    REQUIRE(b.pending() == 0);

    constexpr int kBlocks = 4000, kBlock = 480;
    std::thread writer([&] {
        std::vector<float> x(kBlock);
        float v = 0;
        for (int i = 0; i < kBlocks; ++i) {
            for (auto& s : x)
                s = v++;
            b.write(x.data(), kBlock);
            if (i % 8 == 0)
                std::this_thread::yield();
        }
    });
    std::vector<float> out(2048);
    float expect = 0;
    std::uint64_t total = 0, lost = 0;
    bool ordered = true;
    while (total + lost < static_cast<std::uint64_t>(kBlocks) * kBlock) {
        const auto n = b.read(out.data(), out.size(), &lost);
        for (std::size_t i = 0; i < n; ++i) {
            if (lost == 0 && out[i] != expect)
                ordered = false;
            expect = out[i] + 1;
        }
        total += n;
    }
    writer.join();
    REQUIRE(lost == 0);
    REQUIRE(ordered);
    REQUIRE(total == static_cast<std::uint64_t>(kBlocks) * kBlock);
}
