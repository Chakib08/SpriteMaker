// Minimal self-contained test runner for the core library (no GUI needed).

#include "core/Document.h"
#include "core/Draw.h"
#include "io/Base64.h"
#include "io/PaletteIO.h"
#include "io/PngIO.h"
#include "io/ProjectIO.h"
#include "io/SheetIO.h"

#include <nlohmann/json.hpp>

#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

using namespace sm;

namespace {

int g_failures = 0;
int g_checks = 0;

#define CHECK(cond)                                                                 \
    do {                                                                            \
        ++g_checks;                                                                 \
        if (!(cond)) {                                                              \
            ++g_failures;                                                           \
            std::fprintf(stderr, "  FAILED %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        }                                                                           \
    } while (0)

struct TestCase {
    const char* name;
    std::function<void()> fn;
};
std::vector<TestCase>& registry() {
    static std::vector<TestCase> r;
    return r;
}
struct Register {
    Register(const char* name, std::function<void()> fn) { registry().push_back({name, std::move(fn)}); }
};
#define TEST(name)                                     \
    static void test_##name();                         \
    static Register reg_##name(#name, test_##name);    \
    static void test_##name()

const Rgba kRed = makeRgba(255, 0, 0);
const Rgba kBlue = makeRgba(0, 0, 255);

int countColor(const Image& img, Rgba c) {
    int n = 0;
    for (int y = 0; y < img.height(); ++y)
        for (int x = 0; x < img.width(); ++x)
            if (img.get(x, y) == c) ++n;
    return n;
}

std::filesystem::path tempDir() {
    auto dir = std::filesystem::temp_directory_path() / "spritemaker_tests";
    std::filesystem::create_directories(dir);
    return dir;
}

}  // namespace

TEST(hex_colors) {
    Rgba c = 0;
    CHECK(fromHex("#ff8000", c) && c == makeRgba(255, 128, 0, 255));
    CHECK(fromHex("11223344", c) && c == makeRgba(0x11, 0x22, 0x33, 0x44));
    CHECK(!fromHex("#12345", c));
    CHECK(!fromHex("zzzzzz", c));
    CHECK(toHex(makeRgba(1, 2, 3, 4)) == "#01020304");
}

TEST(blend_over) {
    CHECK(blendOver(kRed, kBlue) == kBlue);
    CHECK(blendOver(kRed, kTransparent) == kRed);
    CHECK(blendOver(kTransparent, withAlpha(kBlue, 100)) == withAlpha(kBlue, 100));
    const Rgba half = blendOver(makeRgba(0, 0, 0), makeRgba(255, 255, 255, 128));
    CHECK(alpha(half) == 255);
    CHECK(red(half) >= 127 && red(half) <= 129);
}

TEST(line_and_rect) {
    Image img(10, 10);
    draw::line(img, {0, 0}, {9, 9}, kRed, 1);
    CHECK(countColor(img, kRed) == 10);
    CHECK(img.get(5, 5) == kRed);

    Image r(10, 10);
    draw::rect(r, {2, 2}, {5, 4}, kRed, 1, false);
    CHECK(countColor(r, kRed) == 10);  // 4x3 outline = 12 - 2 interior
    draw::rect(r, {2, 2}, {5, 4}, kBlue, 1, true);
    CHECK(countColor(r, kBlue) == 12);

    Image clip(4, 4);
    draw::line(clip, {-5, 1}, {10, 1}, kRed, 3);  // off-canvas parts are clipped
    CHECK(countColor(clip, kRed) == 12);
}

TEST(ellipse_symmetric) {
    Image img(9, 9);
    draw::ellipse(img, {0, 0}, {8, 8}, kRed, true);
    CHECK(img.get(4, 4) == kRed);
    CHECK(img.get(0, 0) == kTransparent);
    for (int y = 0; y < 9; ++y)
        for (int x = 0; x < 9; ++x) CHECK(img.get(x, y) == img.get(8 - x, y));
    Image tiny(3, 1);
    draw::ellipse(tiny, {0, 0}, {2, 0}, kRed, false);
    CHECK(countColor(tiny, kRed) == 3);
}

TEST(flood_fill) {
    Image img(8, 8);
    draw::rect(img, {2, 2}, {5, 5}, kRed, 1, false);
    CHECK(draw::floodFill(img, 3, 3, kBlue, true) == 4);  // interior only
    CHECK(img.get(0, 0) == kTransparent);
    CHECK(draw::floodFill(img, 0, 0, kBlue, true) == 64 - 16);
    CHECK(draw::floodFill(img, 0, 0, kBlue, true) == 0);  // same colour: no-op
    CHECK(draw::floodFill(img, 2, 2, makeRgba(0, 255, 0), false) == 12);
}

TEST(flip) {
    Image img(3, 2);
    img.set(0, 0, kRed);
    draw::flipHorizontal(img);
    CHECK(img.get(2, 0) == kRed);
    draw::flipVertical(img);
    CHECK(img.get(2, 1) == kRed);
}

TEST(sprite_layers_frames) {
    Sprite s(16, 16);
    CHECK(s.layerCount() == 1 && s.frameCount() == 1);
    s.cel(0, 0).set(1, 1, kRed);
    const int top = s.addLayer(0, "Top");
    CHECK(top == 1 && s.layer(1).name == "Top");
    s.cel(1, 0).set(1, 1, withAlpha(kBlue, 0));  // transparent pixel above must not hide red
    CHECK(s.flatten(0).get(1, 1) == kRed);
    s.cel(1, 0).set(1, 1, kBlue);
    CHECK(s.flatten(0).get(1, 1) == kBlue);
    s.layer(1).visible = false;
    CHECK(s.flatten(0).get(1, 1) == kRed);

    s.frame(0).hitboxes.push_back({1, 2, 3, 4});
    const int dup = s.addFrame(0, true);
    CHECK(dup == 1 && s.frameCount() == 2);
    CHECK(s.cel(0, 1).get(1, 1) == kRed);
    CHECK(s.frame(1).hitboxes.size() == 1);
    const int blank = s.addFrame(1, false);
    CHECK(s.cel(0, blank).isFullyTransparent() && s.frame(blank).hitboxes.empty());

    s.tags().push_back({"punch", 1, 2, Direction::Forward});
    s.removeFrame(0);
    CHECK(s.tags()[0].from == 0 && s.tags()[0].to == 1);
    s.addFrame(-1, false);  // insert at the front
    CHECK(s.tags()[0].from == 1 && s.tags()[0].to == 2);

    s.moveLayer(1, 0);
    CHECK(s.layer(0).name == "Top");
    s.removeLayer(0);
    s.removeLayer(0);  // last layer is kept
    CHECK(s.layerCount() == 1);
}

TEST(resize_canvas) {
    Sprite s(4, 4);
    s.cel(0, 0).set(0, 0, kRed);
    s.frame(0).hitboxes.push_back({0, 0, 2, 2});
    s.resizeCanvas(8, 6, 2, 1);
    CHECK(s.width() == 8 && s.height() == 6);
    CHECK(s.cel(0, 0).get(2, 1) == kRed);
    CHECK(s.frame(0).hitboxes[0].x == 2 && s.frame(0).hitboxes[0].y == 1);
}

TEST(undo_redo) {
    Document doc(Sprite(8, 8));
    doc.beginCelEdit(0, 0);
    draw::dab(doc.sprite().cel(0, 0), 1, 1, kRed, 1);
    CHECK(doc.endCelEdit("Pencil"));
    CHECK(doc.dirty());

    doc.beginCelEdit(0, 0);
    CHECK(!doc.endCelEdit("Nothing"));  // unchanged strokes leave no undo entry
    CHECK(doc.history().undoCount() == 1);

    doc.snapshot("Add Layer");
    doc.sprite().addLayer(0, "L2");
    doc.markDirty();

    CHECK(doc.undo());
    CHECK(doc.sprite().layerCount() == 1);
    CHECK(doc.undo());
    CHECK(doc.sprite().cel(0, 0).get(1, 1) == kTransparent);
    CHECK(!doc.undo());
    CHECK(doc.redo());
    CHECK(doc.sprite().cel(0, 0).get(1, 1) == kRed);
    CHECK(doc.redo());
    CHECK(doc.sprite().layerCount() == 2);

    // A new edit after undo discards the redo stack.
    doc.undo();
    doc.snapshot("Palette");
    doc.sprite().palette().clear();
    CHECK(!doc.history().canRedo());

    // Cancelling a stroke restores the cel.
    doc.beginCelEdit(0, 0);
    doc.sprite().cel(0, 0).fill(kBlue);
    doc.cancelCelEdit();
    CHECK(doc.sprite().cel(0, 0).get(5, 5) == kTransparent);
}

TEST(base64_roundtrip) {
    for (std::size_t n = 0; n < 10; ++n) {
        std::vector<unsigned char> in(n);
        for (std::size_t i = 0; i < n; ++i) in[i] = static_cast<unsigned char>(i * 37 + 5);
        std::vector<unsigned char> out;
        CHECK(io::base64Decode(io::base64Encode(in.data(), in.size()), out));
        CHECK(out == in);
    }
    std::vector<unsigned char> out;
    CHECK(io::base64Encode(reinterpret_cast<const unsigned char*>("Man"), 3) == "TWFu");
    CHECK(!io::base64Decode("TW=u", out));
    CHECK(!io::base64Decode("abc", out));
}

TEST(project_roundtrip) {
    Sprite s(12, 10);
    s.addLayer(0, "Aura");
    s.layer(1).opacity = 128;
    s.layer(1).locked = true;
    s.addFrame(0, false);
    s.cel(0, 0).set(3, 4, kRed);
    s.cel(1, 1).set(11, 9, withAlpha(kBlue, 77));
    s.frame(1).durationMs = 66;
    s.frame(1).pivot = {6, 9};
    s.frame(1).hitboxes.push_back({1, 2, 3, 4});
    s.frame(0).hurtboxes.push_back({0, 0, 12, 10});
    s.tags().push_back({"ki_blast", 0, 1, Direction::PingPong});

    std::string err;
    auto loaded = io::parseProject(io::serializeProject(s), &err);
    CHECK(loaded.has_value());
    if (loaded) CHECK(*loaded == s);

    const auto path = (tempDir() / "roundtrip.smk").string();
    CHECK(io::saveProject(s, path, &err));
    auto fromDisk = io::loadProject(path, &err);
    CHECK(fromDisk && *fromDisk == s);

    CHECK(!io::parseProject("{\"format\":\"other\"}", &err));
    CHECK(!io::parseProject("not json", &err));
    CHECK(!err.empty());
}

TEST(png_roundtrip) {
    Image img(5, 3);
    img.set(0, 0, kRed);
    img.set(4, 2, withAlpha(kBlue, 10));
    const auto path = (tempDir() / "img.png").string();
    std::string err;
    CHECK(io::savePng(img, path, &err));
    auto back = io::loadImage(path, &err);
    CHECK(back && *back == img);
}

TEST(sheet_export_import) {
    Sprite s(4, 4);
    for (int i = 1; i < 5; ++i) s.addFrame(i - 1, false);
    for (int f = 0; f < 5; ++f) s.cel(0, f).set(f % 4, 0, kRed);
    s.frame(2).hitboxes.push_back({1, 1, 2, 2});

    io::SheetOptions opt;
    opt.padding = 1;
    const auto layout = io::computeSheetLayout(s, opt);
    CHECK(layout.columns == 3 && layout.rows == 2);
    CHECK(layout.width == 3 * 4 + 2 && layout.height == 2 * 4 + 1);
    const Image sheet = io::renderSheet(s, layout);
    CHECK(sheet.get(layout.origins[2].x + 2, layout.origins[2].y) == kRed);

    const auto meta = nlohmann::json::parse(io::sheetJson(s, layout, "x.png"));
    CHECK(meta["frames"].size() == 5);
    CHECK(meta["frames"][2]["hitboxes"][0]["w"] == 2);
    CHECK(meta["frames"][1]["x"] == 5);

    const auto png = (tempDir() / "sheet.png").string();
    std::string err;
    CHECK(io::exportSheet(s, png, opt, &err));
    CHECK(std::filesystem::exists(tempDir() / "sheet.json"));

    io::SheetOptions strip;
    strip.columns = 5;
    const Image stripImg = io::renderSheet(s, io::computeSheetLayout(s, strip));
    CHECK(stripImg.width() == 20 && stripImg.height() == 4);
    auto imported = io::spriteFromSheet(stripImg, 4, 4, &err);
    CHECK(imported && imported->frameCount() == 5);
    if (imported) CHECK(imported->cel(0, 4) == s.cel(0, 4));
    CHECK(!io::spriteFromSheet(stripImg, 0, 4, &err));
}

TEST(hex_palette) {
    const auto path = (tempDir() / "pal.hex").string();
    std::string err;
    std::vector<Rgba> pal = {kRed, kBlue, makeRgba(1, 2, 3)};
    CHECK(io::saveHexPalette(pal, path, &err));
    auto back = io::loadHexPalette(path, &err);
    CHECK(back && *back == pal);
}

int main() {
    for (const TestCase& t : registry()) {
        const int before = g_failures;
        t.fn();
        std::printf("%s %s\n", g_failures == before ? "[ ok ]" : "[FAIL]", t.name);
    }
    std::printf("\n%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
