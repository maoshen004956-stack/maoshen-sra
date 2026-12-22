// SPDX-License-Identifier: AGPL-3.0-only
#include "Library.h"
#include <iostream>

#define CHECK(expression) do { if (!(expression)) { std::cerr << __LINE__ << ": " #expression "\n"; return 1; } } while (false)

int main(int argc, char** argv) {
    using namespace juce;
    CHECK(argc == 2);
    const auto resources = File::getCurrentWorkingDirectory().getChildFile(String::fromUTF8(argv[1]));
    struct Scratch {
        File dir = File::getSpecialLocation(File::tempDirectory).getChildFile("MaoJam-test-" + Uuid().toString());
        ~Scratch() { dir.deleteRecursively(false); }
    } scratch;
    const auto root = scratch.dir;
    CHECK(root.createDirectory().wasOk());
    jam::Library lib(resources, root);
    const auto n = lib.items.size();
    CHECK(n >= 11);
    if (resources.getChildFile("SRA/catalog.json").existsAsFile()) {
        int gm=0, genos=0, styles=0;
        StringArray ids;
        for (const auto& e : lib.items) {
            if (!e.font) ++styles;
            if (e.bank.isEmpty()) continue;
            CHECK(e.file.existsAsFile() && e.bpm>0 && e.num>0 && e.den>0);
            CHECK(e.builtIn && e.name.isNotEmpty() && e.category.isNotEmpty());
            CHECK(lib.find(e.id).file==e.file && !ids.contains(e.id));
            ids.add(e.id);
            if (e.bank=="GM") ++gm;
            if (e.bank=="Genos2") ++genos;
        }
        CHECK(gm==182 && genos==791 && styles==983);
        std::cout << "Library index verified with GM 182, Genos2 791, total 983.\n";
    }
    const auto pop = lib.items.front();
    const auto waltz = lib.find("builtin:07 Amber Waltz.mid");
    const auto font = lib.find("builtin:GeneralUser-GS.sf3");
    CHECK(pop.name == "Velvet Pop" && pop.num == 4 && pop.bpm == 98);
    CHECK(waltz.num == 3 && waltz.den == 4);
    CHECK(font.builtIn && font.font);
    CHECK(lib.remove(font.id).failed() && lib.rollback(pop.id).failed());
    CHECK(lib.remove("user:../../Styles").failed());

    jam::Item imported;
    const auto external = root.getChildFile(String::fromUTF8("现场 · 练习.MID"));
    CHECK(pop.file.copyFileTo(external));
    CHECK(lib.importFile(external, imported).wasOk());
    const auto id = imported.id;
    const auto first = imported.file;
    CHECK(imported.bpm == pop.bpm && !imported.builtIn && !lib.canRollback(id));
    CHECK(waltz.file.copyFileTo(external));
    CHECK(lib.importFile(external, imported).wasOk());
    CHECK(imported.id == id && imported.num == 3 && imported.file != first);
    CHECK(lib.items.size() == n + 1 && lib.canRollback(id));
    // Duplicate imports do not silently displace the backup.
    CHECK(lib.importFile(external, imported).wasOk());
    CHECK(external.replaceWithText("Invalid style payload."));
    CHECK(lib.importFile(external, imported).failed());
    CHECK(lib.find(id).file.hasIdenticalContentTo(waltz.file));
    CHECK(lib.canRollback(id));

    jam::Library afterRestart(resources, root);
    CHECK(afterRestart.find(id).num == 3);
    CHECK(afterRestart.rollback(id).wasOk());
    CHECK(afterRestart.find(id).file == first);
    CHECK(afterRestart.rollback(id).wasOk());
    CHECK(afterRestart.find(id).num == 3);
    const auto third = lib.items[1];
    CHECK(third.file.copyFileTo(external));
    CHECK(afterRestart.importFile(external, imported).wasOk());
    CHECK(!first.exists() && afterRestart.canRollback(id));
    const auto manifest = imported.file.getSiblingFile("item.json");
    auto record = JSON::parse(manifest);
    CHECK(record.isObject());
    record.getDynamicObject()->setProperty("previous", external.getFullPathName());
    CHECK(manifest.replaceWithText(JSON::toString(record)));
    CHECK(!afterRestart.canRollback(id) && afterRestart.rollback(id).failed());
    CHECK(afterRestart.remove(id).wasOk());
    CHECK(!imported.file.exists() && external.existsAsFile());
    afterRestart.scan();
    CHECK(afterRestart.find(id).id.isEmpty() && afterRestart.items.size() == n);

    // Built-in and custom resources may have the same title.
    CHECK(afterRestart.importFile(font.file, imported).wasOk());
    CHECK(imported.font && !imported.builtIn && imported.id != font.id);
    const auto invalid = root.getChildFile("GeneralUser-GS.sf2");
    CHECK(invalid.replaceWithText("RIFFxxxxsfbkxxxx"));
    CHECK(afterRestart.importFile(invalid, imported).failed());
    CHECK(afterRestart.remove(imported.id).wasOk());
    CHECK(font.file.existsAsFile());
    for (const auto* suffix : {"mid", "midi", "sty", "stl", "prs", "sst", "fps", "bcs", "pcs"}) {
        const auto path = root.getChildFile(juce::String("compat.") + suffix);
        CHECK(pop.file.copyFileTo(path));
        CHECK(jam::Library::supports(path));
        CHECK(afterRestart.importFile(path, imported).wasOk());
        afterRestart.scan();
        CHECK(afterRestart.find(imported.id).bpm == pop.bpm);
        CHECK(afterRestart.remove(imported.id).wasOk());
    }
    const auto oversized = root.getChildFile("oversized.sty");
    {
        FileOutputStream stream(oversized);
        CHECK(stream.openedOk() && stream.setPosition(8 * 1024 * 1024));
        CHECK(stream.writeByte(1));
    }
    CHECK(afterRestart.importFile(oversized, imported).failed());
    CHECK(afterRestart.items.size() == n);
    std::cout << "Library updates, rollback, persistence and protected resources passed.\n";
}
