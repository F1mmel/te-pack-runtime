#include "d/d_com_inf_game.h"

#include "mods/service.hpp"
#include "mods/svc/log.h"
#include "mods/svc/resource.h"

#include "twilit_essentials/collection.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <string>
#include <utility>
#include <vector>

DEFINE_MOD();
IMPORT_SERVICE(LogService, svc_log);
IMPORT_SERVICE(ResourceService, svc_resource);
// optional, without TE the pack just does nothing
IMPORT_OPTIONAL_SERVICE(TwilitEssentialsCollectionService, svc_te_collection);

namespace {

// just enough json for res/pack.json, which tp tools writes
struct Json {
    enum Type { Null, Bool, Number, String, Array, Object };

    Type type = Null;
    bool boolean = false;
    double number = 0.0;
    std::string text;
    std::vector<Json> items;
    // keys and values apart, a pair<string, Json> inside Json itself doesnt build with libstdc++
    std::vector<std::string> keys;
    std::vector<Json> values;

    const Json* get(const char* key) const {
        for (size_t i = 0; i < keys.size() && i < values.size(); i++) {
            if (keys[i] == key) return &values[i];
        }

        return nullptr;
    }
};

class JsonParser {
public:
    JsonParser(const char* data, size_t size) : m_pos(data), m_end(data + size) {}

    bool parse(Json& out) {
        if (!value(out)) return false;

        skip_space();
        return m_pos == m_end;
    }

private:
    const char* m_pos;
    const char* m_end;

    void skip_space() {
        while (m_pos < m_end && (*m_pos == ' ' || *m_pos == '\t' || *m_pos == '\n' || *m_pos == '\r')) m_pos++;
    }

    bool literal(const char* word) {
        size_t len = std::strlen(word);
        if (static_cast<size_t>(m_end - m_pos) < len || std::memcmp(m_pos, word, len) != 0) return false;

        m_pos += len;
        return true;
    }

    bool value(Json& out) {
        skip_space();
        if (m_pos >= m_end) return false;

        switch (*m_pos) {
        case '{':
            return object(out);
        case '[':
            return array(out);
        case '"':
            out.type = Json::String;
            return string(out.text);
        case 't':
            out.type = Json::Bool;
            out.boolean = true;
            return literal("true");
        case 'f':
            out.type = Json::Bool;
            return literal("false");
        case 'n':
            return literal("null");
        default:
            return number(out);
        }
    }

    bool number(Json& out) {
        char buffer[64];
        size_t len = 0;
        while (m_pos < m_end && len + 1 < sizeof(buffer) && std::strchr("+-0123456789.eE", *m_pos) != nullptr) {
            buffer[len++] = *m_pos++;
        }
        if (len == 0) return false;

        buffer[len] = '\0';
        char* end = nullptr;
        out.type = Json::Number;
        out.number = std::strtod(buffer, &end);
        return end == buffer + len;
    }

    static void put_utf8(std::string& out, unsigned code) {
        if (code < 0x80) {
            out += static_cast<char>(code);
        } else if (code < 0x800) {
            out += static_cast<char>(0xC0 | (code >> 6));
            out += static_cast<char>(0x80 | (code & 0x3F));
        } else if (code < 0x10000) {
            out += static_cast<char>(0xE0 | (code >> 12));
            out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (code & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | (code >> 18));
            out += static_cast<char>(0x80 | ((code >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (code & 0x3F));
        }
    }

    bool hex4(unsigned& out) {
        if (m_end - m_pos < 4) return false;

        out = 0;
        for (int i = 0; i < 4; i++) {
            char c = *m_pos++;
            out <<= 4;
            if (c >= '0' && c <= '9') out |= static_cast<unsigned>(c - '0');
            else if (c >= 'a' && c <= 'f') out |= static_cast<unsigned>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') out |= static_cast<unsigned>(c - 'A' + 10);
            else return false;
        }
        return true;
    }

    bool string(std::string& out) {
        m_pos++;
        out.clear();
        while (m_pos < m_end) {
            char c = *m_pos++;
            if (c == '"') return true;

            if (c != '\\') {
                out += c;
                continue;
            }
            if (m_pos >= m_end) return false;

            char e = *m_pos++;
            switch (e) {
            case 'n': out += '\n'; break;
            case 't': out += '\t'; break;
            case 'r': out += '\r'; break;
            case 'b': out += '\b'; break;
            case 'f': out += '\f'; break;
            case 'u': {
                unsigned code = 0;
                if (!hex4(code)) return false;

                // surrogate pair, the high half comes first
                if (code >= 0xD800 && code <= 0xDBFF && m_end - m_pos >= 6 && m_pos[0] == '\\' && m_pos[1] == 'u') {
                    m_pos += 2;
                    unsigned low = 0;
                    if (!hex4(low)) return false;

                    code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
                }
                put_utf8(out, code);
                break;
            }
            default:
                out += e;
                break;
            }
        }
        return false;
    }

    bool array(Json& out) {
        m_pos++;
        out.type = Json::Array;
        skip_space();
        if (m_pos < m_end && *m_pos == ']') {
            m_pos++;
            return true;
        }

        while (true) {
            out.items.emplace_back();
            if (!value(out.items.back())) return false;

            skip_space();
            if (m_pos >= m_end) return false;

            char c = *m_pos++;
            if (c == ']') return true;
            if (c != ',') return false;
        }
    }

    bool object(Json& out) {
        m_pos++;
        out.type = Json::Object;
        skip_space();
        if (m_pos < m_end && *m_pos == '}') {
            m_pos++;
            return true;
        }

        while (true) {
            skip_space();
            if (m_pos >= m_end || *m_pos != '"') return false;

            out.keys.emplace_back();
            if (!string(out.keys.back())) return false;

            skip_space();
            if (m_pos >= m_end || *m_pos++ != ':') return false;

            out.values.emplace_back();
            if (!value(out.values.back())) return false;

            skip_space();
            if (m_pos >= m_end) return false;

            char c = *m_pos++;
            if (c == '}') return true;
            if (c != ',') return false;
        }
    }
};

struct PackSlot {
    std::string name;
    std::string description;
    std::string icon;
    std::string modelArc;
    TwilitEssentialsCollectionSlotDesc desc = TWILIT_ESSENTIALS_COLLECTION_SLOT_DESC_INIT;
    int unlockItem = -1;
    int unlockEvent = -1;
    TwilitEssentialsCollectionSlotHandle handle = 0;
};

// deque, TE keeps a pointer to each slot as user data
std::deque<PackSlot> s_slots;

void warn(const char* text) {
    if (svc_log) svc_log->warn(mod_ctx, text);
}

uint32_t slot_unlocked(void* user) {
    const auto* slot = static_cast<const PackSlot*>(user);
    if (slot->unlockItem >= 0 && !dComIfGs_isItemFirstBit(static_cast<u8>(slot->unlockItem))) return 0;

    if (slot->unlockEvent >= 0 && !dComIfGs_isEventBit(static_cast<u16>(slot->unlockEvent))) return 0;

    return 1;
}

double num(const Json& obj, const char* key, double fallback) {
    const Json* v = obj.get(key);
    return v != nullptr && v->type == Json::Number ? v->number : fallback;
}

std::string str(const Json& obj, const char* key) {
    const Json* v = obj.get(key);
    return v != nullptr && v->type == Json::String ? v->text : std::string();
}

void read_vec3(const Json& obj, const char* key, float* out) {
    const Json* v = obj.get(key);
    if (v == nullptr || v->type != Json::Array) return;

    for (size_t i = 0; i < 3 && i < v->items.size(); i++) {
        if (v->items[i].type == Json::Number) out[i] = static_cast<float>(v->items[i].number);
    }
}

bool read_slot(const Json& obj, PackSlot& slot) {
    std::string kind = str(obj, "kind");
    if (kind == "sword") slot.desc.kind = TWILIT_ESSENTIALS_COLLECTION_SWORD;
    else if (kind == "shield") slot.desc.kind = TWILIT_ESSENTIALS_COLLECTION_SHIELD;
    else if (kind == "tunic") slot.desc.kind = TWILIT_ESSENTIALS_COLLECTION_TUNIC;
    else return false;

    slot.name = str(obj, "name");
    slot.description = str(obj, "description");
    slot.icon = str(obj, "icon");
    slot.modelArc = str(obj, "model_arc");

    TwilitEssentialsCollectionSlotDesc& d = slot.desc;
    d.column = static_cast<uint32_t>(num(obj, "column", 0));
    d.base_item = static_cast<uint32_t>(num(obj, "base_item", 0xFF));
    d.icon_arc_file_id = static_cast<uint32_t>(num(obj, "icon_arc_file_id", 0xFFFF));
    d.model_file_id = static_cast<uint32_t>(num(obj, "model_file_id", 0));
    d.sheath_file_id = static_cast<uint32_t>(num(obj, "sheath_file_id", 0xFFFF));
    d.brk_file_id = static_cast<uint32_t>(num(obj, "brk_file_id", 0xFFFF));
    d.scale = static_cast<float>(num(obj, "scale", 1.0));
    d.pad_color = static_cast<uint32_t>(num(obj, "pad_color", 0xFFFFFFFF));
    d.iron_boots_hide_feet = num(obj, "iron_boots_hide_feet", 1) != 0 ? 1u : 0u;
    read_vec3(obj, "offset", d.offset);
    read_vec3(obj, "rotation", d.rotation);

    slot.unlockItem = static_cast<int>(num(obj, "unlock_item", -1));
    slot.unlockEvent = static_cast<int>(num(obj, "unlock_event", -1));
    return true;
}

void add_slots(const Json& pack) {
    const Json* list = pack.get("collection");
    if (list == nullptr || list->type != Json::Array) return;

    for (const Json& entry : list->items) {
        if (entry.type != Json::Object) continue;

        PackSlot& slot = s_slots.emplace_back();
        if (!read_slot(entry, slot)) {
            warn("TE Pack: pack.json has a slot without a valid kind, skipped");
            s_slots.pop_back();
            continue;
        }

        // pointers only now, the strings dont move anymore
        slot.desc.name = slot.name.c_str();
        slot.desc.description = slot.description.c_str();
        slot.desc.icon = slot.icon.empty() ? nullptr : slot.icon.c_str();
        slot.desc.model_arc = slot.modelArc.empty() ? nullptr : slot.modelArc.c_str();
        if (slot.unlockItem >= 0 || slot.unlockEvent >= 0) {
            slot.desc.is_unlocked = slot_unlocked;
            slot.desc.user_data = &slot;
        }

        if (svc_te_collection->add_slot(mod_ctx, &slot.desc, &slot.handle) != MOD_OK) {
            char line[160];
            std::snprintf(line, sizeof(line), "TE Pack: Twilit Essentials refused the slot '%s'", slot.name.c_str());
            warn(line);
            slot.handle = 0;
        }
    }
}

void load_pack() {
    ResourceBuffer buffer = RESOURCE_BUFFER_INIT;
    if (svc_resource->load(mod_ctx, "pack.json", &buffer) != MOD_OK || buffer.data == nullptr) {
        warn("TE Pack: res/pack.json missing");
        return;
    }

    Json pack;
    JsonParser parser(static_cast<const char*>(buffer.data), buffer.size);
    bool ok = parser.parse(pack) && pack.type == Json::Object;
    svc_resource->free(mod_ctx, &buffer);
    if (!ok) {
        warn("TE Pack: res/pack.json is not valid json");
        return;
    }

    add_slots(pack);
}

}

extern "C" {

MOD_EXPORT ModResult mod_initialize(ModError*) {
    // touch the meta records or msvc strips them
    (void)&mod_meta_header_record;
    (void)&mod_meta_import_svc_log;
    (void)&mod_meta_import_svc_resource;
    (void)&mod_meta_import_svc_te_collection;

    if (svc_te_collection == nullptr) {
        warn("TE Pack: Twilit Essentials collection service not found");
        return MOD_OK;
    }

    load_pack();
    return MOD_OK;
}

MOD_EXPORT ModResult mod_update(ModError*) {
    return MOD_OK;
}

MOD_EXPORT ModResult mod_shutdown(ModError*) {
    // give the slots back, TE would otherwise keep calling our unlock callback
    for (PackSlot& slot : s_slots) {
        if (svc_te_collection && slot.handle != 0) svc_te_collection->remove_slot(mod_ctx, slot.handle);
    }
    s_slots.clear();
    return MOD_OK;
}

}
