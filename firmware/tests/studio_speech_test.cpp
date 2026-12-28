// The talking mouth, the soft style and the face colour. With a folder as argument it also writes pictures.
#include "../KoKoH1/src/StudioSpeech.hpp"
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>
using namespace koko::studio;

struct Picture {
    std::vector<std::uint32_t> pixels = std::vector<std::uint32_t>(width * height, background);
    unsigned spans = 0, dots = 0;
    void draw(const Frame& f, const Mouth& m, bool talking, bool soft) {
        static FaceBuffers buffers;
        drawFace(buffers, f, m, talking, soft,
            [&](double x, double y, double r, std::uint32_t color) {
                assert(x - r >= 0 && x + r < width && y - r >= 0 && y + r < height && r > 0 && color <= 0xffffff);
                ++dots;
                for (int yy = static_cast<int>(y - r); yy <= y + r; ++yy) for (int xx = static_cast<int>(x - r); xx <= x + r; ++xx)
                    if ((xx - x) * (xx - x) + (yy - y) * (yy - y) <= r * r) pixels[yy * width + xx] = color;
            },
            [&](int x, int y, int w, std::uint32_t color) {
                assert(x >= 0 && w > 0 && x + w <= width && y >= 0 && y < height && color <= 0xffffff);
                ++spans;
                for (int i = 0; i < w; ++i) pixels[y * width + x + i] = color;
            });
    }
    unsigned lit(int x0, int y0, int x1, int y1) const {
        unsigned n = 0;
        for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) n += pixels[y * width + x] != background;
        return n;
    }
    void save(const std::string& path) const {
        auto* file = std::fopen(path.c_str(), "wb"); assert(file);
        std::fprintf(file, "P6 %d %d 255\n", width, height);
        for (const auto c : pixels) for (const int s : {16, 8, 0}) std::fputc((c >> s) & 255, file);
        std::fclose(file);
    }
};

int main(int argc, char** argv) {
    std::uint32_t seed = 7;
    const auto random = [&] { seed = seed * 1664525 + 1013904223; return seed / 4294967296.0; };
    const auto frame = [](Expression e, double age = 1) { return Frame{e, poses[static_cast<unsigned>(e)], {0, 0}, 1, 0, age}; };
    { // The mouth opens and closes all the time, never jumps, and closes soon after the voice.
        Speech speech;
        double before = 0; unsigned openings = 0, closings = 0; bool open = false;
        for (double now = 0; now < 60000; now += 40) {
            const auto& m = speech.step(now, true, random);
            assert(m.openness >= 0 && m.openness < .85 && std::abs(m.openness - before) < .55 && m.spread > .2 && m.spread < .9);
            if (!open && m.openness > .4) { open = true; ++openings; }
            if (open && m.openness < .35) { open = false; ++closings; }
            before = m.openness;
        }
        assert(openings > 60 && closings > 60 && openings < 500);
        for (double now = 60000; now < 60400; now += 40) speech.step(now, false, random);
        assert(speech.step(60400, false, random).openness == 0);
    }
    for (const bool soft : {false, true}) for (unsigned e = 0; e < poses.size(); ++e) for (const double open : {0., .1, .3, .8}) {
        const auto f = frame(static_cast<Expression>(e));
        Picture talking, quiet;
        talking.draw(f, {open, .85}, true, soft);
        quiet.draw(f, {}, false, soft);
        assert(talking.lit(60, 40, 260, 145) > 500 && (soft ? talking.dots == 0 : talking.spans == 0));
        for (const auto c : talking.pixels) assert(((c >> 16) & 255) <= ((c >> 0) & 255)); // no pink: neither blush nor hearts
        if (open > .5) assert(talking.pixels[159 * width + 160] == background); // a hole, not a smile
        if (argc > 1) talking.save(std::string(argv[1]) + "/talk-" + (soft ? "soft-" : "pixel-") + std::to_string(e) + "-" + std::to_string(static_cast<int>(open * 10)) + ".ppm");
        if (argc > 1) quiet.save(std::string(argv[1]) + "/quiet-" + (soft ? "soft-" : "pixel-") + std::to_string(e) + ".ppm");
    }
    { // The colour of Studio is the colour of the eyes, the default one stays exactly the same.
        auto f = frame(Expression::neutral);
        assert(gradient(100) == gradient(100, defaultColor) && gradient(56 + 123 * .48, 0xff8844) == 0xff8844);
        Picture blue, orange;
        blue.draw(f, {}, false, false);
        f.color = 0xff8844; orange.draw(f, {}, false, false);
        assert(blue.dots == orange.dots && blue.pixels != orange.pixels);
    }
    { // A blink in the soft style leaves a thin line, and the whole range of the gaze stays on the screen.
        for (const Point gaze : {Point{-12, -6}, {12, 6}}) for (const double open : {.1, 1.}) for (unsigned e = 0; e < poses.size(); ++e) {
            auto f = frame(static_cast<Expression>(e), .1);
            f.gaze = gaze; f.openness = open; f.breath = 1;
            Picture p; p.draw(f, {}, false, true);
            assert(p.lit(50, 40, 150, 160) > 40 && p.lit(170, 40, 270, 160) > 40);
        }
    }
    std::puts("studio speech");
}
