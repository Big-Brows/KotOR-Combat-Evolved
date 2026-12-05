#pragma once

#include "k1sandboxmodule.h"
#include "exofile.h"
#include "exolocstring.h"
#include "resgff.h"
#include "nwportrait.h"
#include <algorithm>
#include <cstring>
#include <vector>

namespace K1SandboxSaves {
struct PartyResource {
    CExoString name;
    unsigned short type;
    std::vector<unsigned char> bytes;
};

struct PartyImport {
    std::vector<PartyResource> resources;
    std::vector<int> members;
    unsigned int credits = 0;
    bool active = false;
};

inline PartyImport& PendingParty()
{
    static PartyImport party;
    return party;
}

inline CExoString& CampaignSavePath()
{
    static CExoString path;
    return path;
}

inline void UseSandboxSavePath(bool enabled)
{
    if (!std::getenv("K1_SANDBOX_DEVELOPER"))
        return;
    auto* aliases = g_pExoBase->m_pAliasList;
    auto& campaign = CampaignSavePath();
    if (enabled && campaign.IsEmpty()) {
        campaign = aliases->GetAliasPath("SAVES", 0);
        if (!campaign.IsEmpty())
            aliases->ChangePath("SAVES", campaign + "../sandbox-saves");
    } else if (!enabled && !campaign.IsEmpty()) {
        aliases->ChangePath("SAVES", campaign);
        campaign = "";
    }
    if (!enabled)
        PendingParty() = {};
}
struct Character {
    CExoString name;
    CExoString slot;
    CResRef portrait;
    unsigned int played = 0;
    int level = 0;
    bool sandbox = false;
};

struct Range {
    unsigned int offset;
    unsigned int size;
};

template <class T>
bool Read(CExoFile& file, Range range, unsigned int offset, T& value)
{
    if (offset > range.size || sizeof(value) > range.size - offset)
        return false;
    return file.Seek(range.offset + offset, SEEK_SET) != 0 &&
           file.Read(&value, 1, sizeof(value)) == sizeof(value);
}

// A K1 save contains a module archive, which in turn contains the player IFO.
// Keep both archive lookups confined to the enclosing resource.
inline Range Resource(CExoFile& file, Range archive, CResRef name, unsigned short type)
{
    struct Header {
        char signature[8];
        unsigned int stringCount, stringBytes, count, strings, keys, resources;
    } header{};
    struct Key { char name[16]; unsigned int index; unsigned short type, padding; };
    static_assert(sizeof(Key) == 24, "ERF keys are 24 bytes");
    if (!Read(file, archive, 0, header) ||
        (std::memcmp(header.signature, "MOD V1.0", 8) &&
         std::memcmp(header.signature, "SAV V1.0", 8)) ||
        header.keys > archive.size || header.resources > archive.size ||
        header.count > (archive.size - header.keys) / sizeof(Key) ||
        header.count > (archive.size - header.resources) / sizeof(Range))
        return {};

    for (unsigned int i = 0; i < header.count; ++i) {
        Key key{};
        if (!Read(file, archive, header.keys + i * sizeof(Key), key))
            return {};
        if (key.type != type || CResRef(reinterpret_cast<unsigned char*>(key.name)) != name)
            continue;
        Range entry{};
        if (key.index >= header.count ||
            !Read(file, archive, header.resources + key.index * sizeof(Range), entry) ||
            entry.offset > archive.size || entry.size > archive.size - entry.offset)
            return {};
        return {archive.offset + entry.offset, entry.size};
    }
    return {};
}

// Supply read-only bytes to the existing GFF reader without registering mounts
// or extracting resources into the campaign's working directories.
class FileGff : public CResGFF {
public:
    ~FileGff() override
    {
        OnResourceFreed();
        m_pFileData = nullptr;
    }

    bool Open(CExoFile& file, Range range, const char* type)
    {
        constexpr unsigned int maxBytes = 16 * 1024 * 1024;
        GFFHeader header{};
        if (range.size > maxBytes || !Read(file, range, 0, header))
            return false;
        const auto fits = [&](unsigned int offset, unsigned int count, unsigned int stride) {
            return offset <= range.size && count <= (range.size - offset) / stride;
        };
        if (!header.nStructCount ||
            !fits(header.nStructOffset, header.nStructCount, 12) ||
            !fits(header.nFieldOffset, header.nFieldCount, 12) ||
            !fits(header.nLabelOffset, header.nLabelCount, 16) ||
            !fits(header.nFieldDataOffset, header.nFieldDataCount, 1) ||
            !fits(header.nFieldIndicesOffset, header.nFieldIndicesCount, 1) ||
            !fits(header.nListIndicesOffset, header.nListIndicesCount, 1))
            return false;
        m_bytes.resize(range.size);
        if (!file.Seek(range.offset, SEEK_SET) ||
            file.Read(m_bytes.data(), 1, range.size) != range.size)
            return false;
        SetFileType(type);
        m_pFileData = m_bytes.data();
        m_nSize = range.size;
        return OnResourceServiced() != 0;
    }

    bool WriteCharacter(const CResStruct& player)
    {
        // Re-root the IFO's validated GFF at the player record and omit fields
        // that would carry campaign scripts or active world state into Dune Sea.
        GFFHeader header{};
        std::memcpy(&header, m_bytes.data(), sizeof(header));
        if (player.nStructIndex >= header.nStructCount)
            return false;
        CResGFFStruct record{};
        std::memcpy(&record, m_bytes.data() + header.nStructOffset +
                    player.nStructIndex * sizeof(record), sizeof(record));
        if (record.nFieldCount < 2 || record.nDataOrDataOffset > header.nFieldIndicesCount ||
            record.nFieldCount > (header.nFieldIndicesCount - record.nDataOrDataOffset) / 4)
            return false;
        auto* indices = m_bytes.data() + header.nFieldIndicesOffset + record.nDataOrDataOffset;
        unsigned int kept = 0;
        for (unsigned int i = 0; i < record.nFieldCount; ++i) {
            unsigned int index;
            std::memcpy(&index, indices + i * 4, 4);
            if (index >= header.nFieldCount)
                return false;
            CResGFFField field{};
            std::memcpy(&field, m_bytes.data() + header.nFieldOffset + index * sizeof(field), sizeof(field));
            if (field.nLabelIndex >= header.nLabelCount)
                return false;
            char label[17]{};
            std::memcpy(label, m_bytes.data() + header.nLabelOffset + field.nLabelIndex * 16, 16);
            if (!std::strncmp(label, "Script", 6) || !std::strncmp(label, "PM_", 3) ||
                !std::strcmp(label, "Conversation") || !std::strcmp(label, "DetectMode") ||
                !std::strcmp(label, "StealthMode"))
                continue;
            std::memcpy(indices + kept++ * 4, &index, 4);
        }
        if (kept < 2)
            return false;
        record.nFieldCount = kept;
        record.nType = 0xffffffff;
        std::memcpy(m_bytes.data() + header.nStructOffset, &record, sizeof(record));
        std::memcpy(m_bytes.data(), "BIC ", 4);
        CExoFile output("TEMP:temp", RESTYPE_BIC, CExoString("wb"));
        return output.FileOpened() && output.Write(m_bytes.data(), 1,
            static_cast<unsigned int>(m_bytes.size())) == m_bytes.size();
    }

private:
    std::vector<unsigned char> m_bytes;
};

inline bool ReadCharacter(const CExoString& dir, Character& character, bool copy = false)
{
    CExoFile corrupt(dir + "/CORRUPT", RESTYPE_RES, CExoString("rb"));
    if (corrupt.FileOpened())
        return false;
    CExoFile info(dir + "/savenfo", RESTYPE_RES, CExoString("rb"));
    const int infoSize = info.GetSize();
    FileGff metadata;
    CResStruct root{};
    if (!info.FileOpened() || infoSize <= 0 ||
        !metadata.Open(info, {0, static_cast<unsigned int>(infoSize)}, "NFO ") ||
        !metadata.GetTopLevelStruct(&root))
        return false;

    int found = 0;
    const auto module = metadata.ReadFieldCExoString(&root, const_cast<char*>("LASTMODULE"), found, CExoString());
    if (!found || module.IsEmpty())
        return false;
    character.sandbox = K1IsSandboxModule(module);
    character.portrait = metadata.ReadFieldCResRef(&root, const_cast<char*>("PORTRAIT0"), found, CResRef());
    character.played = metadata.ReadFieldDWORD(&root, const_cast<char*>("TIMEPLAYED"), found, 0);

    CExoFile save(dir + "/SAVEGAME", RESTYPE_SAV, CExoString("rb"));
    const int size = save.GetSize();
    if (!save.FileOpened() || size <= 0)
        return false;
    const auto packed = Resource(save, {0, static_cast<unsigned int>(size)}, CResRef(module), RESTYPE_SAV);
    const auto ifo = Resource(save, packed, CResRef("module"), RESTYPE_IFO);
    FileGff data;
    CResList players{};
    CResStruct player{};
    if (!data.Open(save, ifo, "IFO ") || !data.GetTopLevelStruct(&root) ||
        !data.GetList(&players, &root, const_cast<char*>("Mod_PlayerList")) ||
        !data.GetListElement(&player, &players, 0))
        return false;

    if (copy) {
        auto& pending = PendingParty();
        pending = {};
        if (!data.WriteCharacter(player))
            return false;
        if (!character.sandbox)
            return true;
        const Range archive{0, static_cast<unsigned int>(size)};
        const auto stage = [&](const char* name, unsigned short type) {
            const auto entry = Resource(save, archive, CResRef(name), type);
            if (entry.size == 0)
                return true;
            if (entry.size > 16 * 1024 * 1024 || !save.Seek(entry.offset, SEEK_SET))
                return false;
            PartyResource resource{CExoString(name), type, std::vector<unsigned char>(entry.size)};
            if (save.Read(resource.bytes.data(), 1, entry.size) != entry.size)
                return false;
            pending.resources.push_back(std::move(resource));
            return true;
        };
        bool staged = stage("INVENTORY", RESTYPE_RES);
        for (int i = 0; staged && i < 9; ++i) {
            char name[16];
            snprintf(name, sizeof(name), "AVAILNPC%d", i);
            staged = stage(name, RESTYPE_UTC);
        }
        if (!staged) {
            pending = {};
            return false;
        }
        CExoFile partyFile(dir + "/PARTYTABLE", RESTYPE_RES, CExoString("rb"));
        FileGff party;
        const int partySize = partyFile.FileOpened() ? partyFile.GetSize() : 0;
        if (partySize > 0 && party.Open(partyFile, {0, static_cast<unsigned int>(partySize)}, "PT  ") &&
            party.GetTopLevelStruct(&root)) {
            pending.credits = party.ReadFieldDWORD(&root, const_cast<char*>("PT_GOLD"), found, 0);
            CResList members{};
            if (party.GetList(&members, &root, const_cast<char*>("PT_MEMBERS"))) {
                for (unsigned int i = 0; i < party.GetListCount(&members) && i < 2; ++i) {
                    CResStruct entry{};
                    if (!party.GetListElement(&entry, &members, i))
                        continue;
                    const int member = party.ReadFieldINT(&entry, const_cast<char*>("PT_MEMBER_ID"), found, -1);
                    if (member >= 0 && member < 9 &&
                        std::find(pending.members.begin(), pending.members.end(), member) == pending.members.end())
                        pending.members.push_back(member);
                }
            }
        }
        pending.active = true;
        return staged;
    }
    CSWPortrait portrait;
    const auto portraitId = data.ReadFieldWORD(&player, const_cast<char*>("PortraitId"), found, 0xffff);
    if (found && portrait.SetPortraitId(portraitId)) {
        // Desktop K1 ships the portrait at its base resref in the GUI pack.
        const auto ref = portrait.GetPortrait(0);
        if (ref.IsValid())
            character.portrait = ref;
    }
    const auto readName = [&](const char* field) {
        const CExoLocString loc = data.ReadFieldCExoLocString(&player, const_cast<char*>(field), found, CExoLocString());
        CExoString name;
        int language = 0;
        unsigned char gender = 0;
        loc.GetString(0u, &language, &name, &gender);
        return name;
    };
    character.name = readName("FirstName");
    if (character.name.IsEmpty())
        return false;
    const auto lastName = readName("LastName");
    if (!lastName.IsEmpty())
        character.name = character.name + " " + lastName;

    CResList classes{};
    if (data.GetList(&classes, &player, const_cast<char*>("ClassList"))) {
        for (unsigned int i = 0; i < data.GetListCount(&classes) && i < 3; ++i) {
            CResStruct entry{};
            if (data.GetListElement(&entry, &classes, i))
                character.level += data.ReadFieldSHORT(&entry, const_cast<char*>("ClassLevel"), found, 0);
        }
    }
    return true;
}

inline std::vector<Character> List()
{
    std::vector<Character> characters;
    const auto* preview = std::getenv("K1_SANDBOX_PREVIEW_SAVES");
    if (preview && *preview) {
        auto* aliases = g_pExoBase->m_pAliasList;
        if (aliases->GetAliasPath("SANDBOXPREVIEW", 0).IsEmpty())
            aliases->Add("SANDBOXPREVIEW", CExoString(preview));
    }
    const char* roots[] = {"SAVES:", "SAVES:../sandbox-saves/", "SANDBOXPREVIEW:"};
    for (int source = 0; source < (preview && *preview ? 3 : 2); ++source) {
        const CExoString root(roots[source]);
        CExoArrayList<CExoString> slots;
        g_pExoBase->GetDirectoryList(&slots, root, RESTYPE_INVALID, 1, 1, 0);
        for (int i = 0; i < slots.m_count; ++i) {
            Character entry;
            entry.slot = root + slots.m_pArray[i];
            if (slots.m_pArray[i].Find(CExoString(" - "), 0) < 0 ||
                !ReadCharacter(entry.slot, entry) || (source == 2 && !entry.sandbox))
                continue;
            auto same = std::find_if(characters.begin(), characters.end(), [&](const Character& prior) {
                return prior.sandbox == entry.sandbox && prior.name == entry.name &&
                       prior.portrait == entry.portrait;
            });
            if (same == characters.end())
                characters.push_back(entry);
            else if (entry.played >= same->played)
                *same = entry;
        }
    }
    std::stable_sort(characters.begin(), characters.end(), [](const Character& a, const Character& b) {
        return a.played > b.played;
    });
    return characters;
}
}
