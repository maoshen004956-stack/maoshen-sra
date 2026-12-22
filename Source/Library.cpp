// SPDX-License-Identifier: AGPL-3.0-only
#include "Library.h"
#include "Engine.h"
#include <algorithm>
#include <cstring>

namespace jam {
namespace {
using namespace juce;
constexpr int MiB = 1024 * 1024;
constexpr auto indexName = "item.json";
constexpr auto userPrefix = "user:";

Result error(const char* text) { return Result::fail(String::fromUTF8(text)); }
bool isFont(const File& f) { return f.hasFileExtension(Library::soundExtensions); }
bool isStyle(const File& f) { return f.hasFileExtension(Library::styleExtensions); }
bool isToken(const String& name) {
    return name.length() == 32 && name.containsOnly("0123456789abcdef");
}
bool validTitle(const String& title) {
    if (title.isEmpty() || title.startsWithChar('.') || title.length() > 255) return false;
    for (auto c : title)
        if (c < 32 || c == 127 || (c >= 0x202a && c <= 0x202e) || (c >= 0x2066 && c <= 0x2069)) return false;
    return true;
}
bool ordered(const Item& a, const Item& b) {
    if (a.font != b.font) return !a.font;
    if (a.builtIn != b.builtIn) return a.builtIn;
    if (a.font && a.builtIn && a.id!=b.id) {
        if (a.id=="builtin:GeneralUser-GS.sf3") return true;
        if (b.id=="builtin:GeneralUser-GS.sf3") return false;
    }
    if (a.bank != b.bank) {
        if (a.bank.isEmpty() || b.bank.isEmpty()) return a.bank.isEmpty();
        return a.bank == "GM";
    }
    return a.builtIn ? a.file.getFileName().compareNatural(b.file.getFileName()) < 0
                     : a.name.compareNatural(b.name) < 0;
}

Result checkFile(const File& f, bool factory=false) {
    if (f.isSymbolicLink() || !f.existsAsFile()) return error("文件不可用，请先下载到本机。");
    if (!isFont(f) && !isStyle(f)) return error("请选择 SF2、SF3 音源或兼容 SRA 的伴奏风格。");
    const auto size = f.getSize();
    if (size < 12) return error("文件为空或不完整。");
    if (isFont(f) && size > (factory ? 160 : 96) * MiB) return error("音源文件不能超过 96 MiB。");
    if (!isFont(f) && size > 8 * MiB) return error("伴奏风格文件不能超过 8 MiB。");
    return Result::ok();
}

// Read once, validate exactly those bytes and persist that same snapshot.
// FileInputStream's fixed-size read also bounds changes to an external file.
Result validate(Item& item, MemoryBlock& bytes) {
    if (auto r = checkFile(item.file); r.failed()) return r;
    FileInputStream in(item.file);
    const auto size = in.getTotalLength();
    if (in.failedToOpen() || size < 12 || size > (item.font ? 96 : 8) * MiB)
        return error("无法读取文件，请检查权限和文件大小。");
    bytes.setSize(static_cast<size_t>(size));
    if (in.read(bytes.getData(), static_cast<int>(size)) != size)
        return error("读取不完整，请重新选择文件。");
    Engine probe;
    if (item.font) {
        const auto* raw = static_cast<const char*>(bytes.getData());
        if (std::memcmp(raw, "RIFF", 4) || std::memcmp(raw + 8, "sfbk", 4)
            || !probe.loadFont(raw, bytes.getSize()))
            return error("无法解码此音源，请使用有效的 SF2 或 SF3 文件。");
    } else {
        if (!probe.loadStyle(bytes.getData(), bytes.getSize()))
            return error("无法识别此伴奏风格。普通 MIDI 歌曲不能直接作为伴奏风格导入。");
        const auto s = probe.status();
        item.bpm = s.tempo;
        item.num = s.beats_per_bar;
        item.den = s.note_value;
    }
    return Result::ok();
}

bool writeChecked(const File& dest, const void* data, size_t size) {
    TemporaryFile temp(dest, TemporaryFile::useHiddenFile);
    {
        FileOutputStream stream(temp.getFile());
        if (!stream.openedOk() || !stream.write(data, size)) return false;
        stream.flush();
        if (stream.getStatus().failed()) return false;
    }
    return temp.getFile().getSize() == static_cast<int64>(size)
        && temp.overwriteTargetFileWithTemporary();
}

// Each private entry has immutable payloads and one atomically replaced
// pointer. A failed update leaves both previously published versions intact.
bool commit(const File& folder, const Item& item, const File& prior) {
    auto* obj = new DynamicObject;
    const var json(obj);
    obj->setProperty("version", 1);
    obj->setProperty("name", item.name);
    obj->setProperty("current", item.file.getFileName());
    obj->setProperty("previous", prior.getFileName());
    obj->setProperty("bytes", item.file.getSize());
    obj->setProperty("bpm", item.bpm);
    obj->setProperty("num", item.num);
    obj->setProperty("den", item.den);
    const auto text = JSON::toString(json);
    return writeChecked(folder.getChildFile(indexName), text.toRawUTF8(), text.getNumBytesAsUTF8());
}

File payload(const File& folder, const String& name) {
    // Never interpret a caller-supplied path, even from restored metadata.
    if (!isToken(name.substring(0, 32)) || name[32] != '.' || name.length() > 37
        || !name.substring(33).containsOnly("abcdefghijklmnopqrstuvwxyz0123456789"))
        return {};
    const auto f = folder.getChildFile(name);
    return checkFile(f).wasOk() ? f : File();
}
struct Record { Item current; File previous; };
Record readRecord(const File& folder) {
    if (folder == File() || folder.isSymbolicLink() || !folder.isDirectory() || !isToken(folder.getFileName()))
        return {};
    const auto manifest = folder.getChildFile(indexName);
    if (manifest.isSymbolicLink() || !manifest.existsAsFile() || manifest.getSize() > 8192) return {};
    const auto meta = JSON::parse(manifest);
    if (!meta.isObject() || int(meta["version"]) != 1) return {};
    const auto name = meta["name"].toString();
    const auto f = payload(folder, meta["current"].toString());
    if (!validTitle(name) || f == File() || f.getSize() != static_cast<int64>(meta["bytes"])) return {};
    auto prior = payload(folder, meta["previous"].toString());
    if (prior == f || isFont(prior) != isFont(f)) prior = File();
    return {{userPrefix + folder.getFileName(), name, f, isFont(f), false,
             int(meta["bpm"]), int(meta["num"]), int(meta["den"])}, prior};
}
} // namespace

Library::Library(juce::File resources, juce::File data)
    : resourcesRoot(resources), libraryRoot(data.getChildFile("Library-v1")) {
    scan();
}

void Library::scan() {
    items.clear();
    for (bool font : {false, true}) {
        const auto dir = resourcesRoot.getChildFile(font ? "Sounds" : "Styles");
        for (const auto& f : dir.findChildFiles(File::findFiles | File::ignoreHiddenFiles, false)) {
            if (!(font ? isFont(f) : isStyle(f)) || checkFile(f,true).failed()) continue;
            auto title = f.getFileNameWithoutExtension();
            if (!font && title.length() > 3 && title.substring(0, 2).containsOnly("0123456789")
                    && title[2] == ' ') title = title.substring(3).trim();
            Item built{String("builtin:") + f.getFileName(), title, f, font, true};
            if (!font) {
                MemoryBlock bytes;
                if (validate(built, bytes).failed()) continue;
            }
            items.push_back(built);
        }
    }
    // Read the preflighted index once. Do not decode hundreds of MIDI styles
    // on the UI thread at launch. load() still checks the selected file.
    const auto dir = resourcesRoot.getChildFile("SRA");
    const auto index = JSON::parse(dir.getChildFile("catalog.json"));
    if (auto* rows = index.getArray()) {
        for (const auto& v : *rows) {
            const auto leaf = v["file"].toString();
            if (leaf.isEmpty() || leaf.containsAnyOf("/\\:")) continue;
            const auto file = dir.getChildFile(leaf);
            if (!isStyle(file) || !file.existsAsFile() || file.getSize()!=int(v["size"])) continue;
            Item style{"sra:" + v["id"].toString(), v["name"].toString(), file, false, true,
                       int(v["bpm"]), int(v["num"]), int(v["den"])};
            style.bank = v["bank"].toString();
            style.category = v["group"].toString();
            style.tags = style.bank + " " + style.category + " " + v["id"].toString();
            items.push_back(std::move(style));
        }
    }
    if (libraryRoot.isDirectory() && !libraryRoot.isSymbolicLink()) {
        for (const auto& folder : libraryRoot.findChildFiles(File::findDirectories, false)) {
            const auto item = readRecord(folder).current;
            if (item.id.isNotEmpty()) items.push_back(item);
        }
    }
    std::sort(items.begin(), items.end(), ordered);
}

Item Library::find(String id) const {
    for (const auto& item : items)
        if (item.id == id) return item;
    return {};
}

void Library::publish(const Item& item) {
    for (auto& current : items) {
        if (current.id == item.id) { current = item; return; }
    }
    items.insert(std::lower_bound(items.begin(), items.end(), item, ordered), item);
}

File Library::entry(String id) const {
    const auto key = id.substring(String(userPrefix).length());
    if (!id.startsWith(userPrefix) || !isToken(key) || libraryRoot.isSymbolicLink()) return {};
    return libraryRoot.getChildFile(key);
}

Result Library::importFile(File source, Item& result) {
    if (auto r = checkFile(source); r.failed()) return r;
    auto title = source.getFileNameWithoutExtension().trim();
   #if JUCE_MAC || JUCE_IOS
    title = title.convertToPrecomposedUnicode();
   #endif
    if (!validTitle(title)) return error("请先为文件设置有效的名称。");
    if (libraryRoot.isSymbolicLink() || libraryRoot.createDirectory().failed())
        return error("无法创建本地资源库。");

    Item item{userPrefix + Uuid().toString(), title, source, isFont(source), false};
    Record old;
    for (const auto& match : items) {
        if (match.builtIn || match.font != item.font || !match.name.equalsIgnoreCase(title)) continue;
        old = readRecord(entry(match.id));
        if (old.current.file != match.file) return error("资源库已变化，请刷新后重试。");
        if (match.file.hasIdenticalContentTo(source)) { result = match; return Result::ok(); }
        item.id = match.id;
        item.name = match.name;
        break;
    }
    // Keeping the previous version only changes a pointer, no second copy.
    const auto freeBytes = libraryRoot.getBytesFreeOnVolume();
    if (freeBytes < source.getSize() + 2 * MiB)
        return error("存储空间不足，无法保存新版本。");
    MemoryBlock bytes;
    if (auto r = validate(item, bytes); r.failed()) return r;

    const auto folder = entry(item.id);
    if (folder == File() || folder.isSymbolicLink() || folder.createDirectory().failed())
        return error("资源目录不可写。");
    item.file = folder.getChildFile(Uuid().toString() + source.getFileExtension().toLowerCase());
    if (!writeChecked(item.file, bytes.getData(), bytes.getSize()) || !commit(folder, item, old.current.file)) {
        item.file.deleteFile();
        if (old.current.id.isEmpty()) folder.deleteFile();
        return error("保存失败，原有版本未更改。请检查剩余空间和写入权限。");
    }
    if (old.previous != File()) old.previous.deleteFile();
    publish(item);
    result = item;
    return Result::ok();
}

bool Library::canRollback(String id) const {
    return readRecord(entry(id)).previous != File();
}

Result Library::rollback(String id) {
    const auto folder = entry(id);
    auto record = readRecord(folder);
    if (record.previous == File()) return error("没有可恢复的上一版本。");
    std::swap(record.current.file, record.previous);
    MemoryBlock bytes;
    if (auto r = validate(record.current, bytes); r.failed()) return r;
    if (!commit(folder, record.current, record.previous))
        return error("未能恢复上一版本，当前版本未更改。");
    publish(record.current);
    return Result::ok();
}

Result Library::remove(String id) {
    const auto folder = entry(id);
    const auto record = readRecord(folder);
    if (record.current.id.isEmpty()) return error("内置资源或无效条目不能删除。");
    if (!folder.getChildFile(indexName).deleteFile()) return error("无法删除，请检查写入权限。");
    record.current.file.deleteFile();
    if (record.previous != File()) record.previous.deleteFile();
    folder.deleteFile();
    items.erase(std::remove_if(items.begin(), items.end(), [&](const Item& item) { return item.id == id; }),
                items.end());
    return Result::ok();
}
} // namespace jam
