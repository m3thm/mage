#include "GltfImage.h"

#include <charconv>
#include <stdexcept>
#include <string>
#include <string_view>

namespace mage::GltfLoader::detail {
namespace {

    using Text = std::string_view;

    // cgltf already parsed this JSON. Inspect only the original spelling of
    // texture-related fields that can lose information during integer conversion.
    class Fields {
    public:
        explicit Fields(Text json) : rest(json) {}

        void check() {
            object([&](Text key) {
                if (key == "materials" || key == "textures" || key == "images" || key == "samplers") {
                    array(key);
                } else {
                    skip();
                }
            });
        }

    private:
        Text rest;

        [[noreturn]] static void invalid(Text field) {
            throw std::runtime_error("invalid glTF texture field: " + std::string(field));
        }

        char peek() {
            const auto start = rest.find_first_not_of(" \t\r\n");
            if (start == Text::npos) {
                invalid("unexpected end of JSON");
            }
            rest.remove_prefix(start);
            return rest.front();
        }

        bool take(char ch) {
            if (peek() != ch) {
                return false;
            }
            rest.remove_prefix(1);
            return true;
        }

        void require(char ch) {
            if (!take(ch)) {
                invalid("expected " + std::string(1, ch));
            }
        }

        Text quoted() {
            require('"');
            for (std::size_t i = 0; i < rest.size(); ++i) {
                if (rest[i] == '"') {
                    const auto result = rest.substr(0, i);
                    rest.remove_prefix(i + 1);
                    return result;
                }
                if (rest[i] == '\\') {
                    ++i;
                }
            }
            invalid("unterminated string");
        }

        Text scalar() {
            const auto end = rest.find_first_of(" \t\r\n,]}");
            if (!end || end == Text::npos) {
                invalid("scalar");
            }
            const auto value = rest.substr(0, end);
            rest.remove_prefix(end);
            return value;
        }

        // Skip unrelated subtrees without recursion, including extras and extensions.
        void skip() {
            if (peek() == '"') {
                quoted();
                return;
            }
            if (peek() != '[' && peek() != '{') {
                scalar();
                return;
            }
            std::size_t depth = 0;
            do {
                const auto next = rest.find_first_of("\"[]{}");
                if (next == Text::npos) {
                    invalid("unterminated container");
                }
                rest.remove_prefix(next);
                const char ch = rest.front();
                if (ch == '"') {
                    quoted();
                } else {
                    rest.remove_prefix(1);
                    if (ch == '[' || ch == '{') {
                        ++depth;
                    } else {
                        --depth;
                    }
                }
            } while (depth);
        }

        template<class Visit>
        void object(Visit visit) {
            require('{');
            if (!take('}')) {
                do {
                    const auto name = quoted();
                    require(':');
                    visit(name);
                } while (take(','));
                require('}');
            }
        }

        void integer(Text name, bool positive = false) {
            peek();
            const auto token = scalar();
            int value = 0;
            const auto end = token.data() + token.size();
            const auto parsed = std::from_chars(token.data(), end, value);
            if (parsed.ec != std::errc{} || parsed.ptr != end || token.front() == '-' ||
                (token.size() > 1 && token.front() == '0') || (positive && value == 0)) {
                invalid(name);
            }
        }

        void binding(Text slot) {
            bool indexed = false;
            object([&](Text field) {
                if (field == "index") {
                    integer(field);
                    indexed = true;
                } else if (field == "texCoord") {
                    integer(field);
                } else {
                    skip();
                }
            });
            if (!indexed) {
                invalid(slot);
            }
        }

        void field(Text owner, Text key) {
            if (owner == "materials" && key == "pbrMetallicRoughness") {
                object([&](Text name) { field(key, name); });
            } else if ((owner == "materials" && (key == "normalTexture" ||
                key == "occlusionTexture" || key == "emissiveTexture")) ||
                (owner == "pbrMetallicRoughness" && (key == "baseColorTexture" ||
                key == "metallicRoughnessTexture"))) {
                binding(key);
            } else if ((owner == "textures" && (key == "source" || key == "sampler")) ||
                (owner == "images" && key == "bufferView")) {
                integer(key);
            } else if (owner == "samplers" && (key == "wrapS" || key == "wrapT" ||
                key == "minFilter" || key == "magFilter")) {
                integer(key, true);
            } else {
                skip();
            }
        }

        void array(Text owner) {
            require('[');
            if (!take(']')) {
                do {
                    object([&](Text key) { field(owner, key); });
                } while (take(','));
                require(']');
            }
        }
    };

}

    void checkTextureFields(const char* json, std::size_t size) {
        Fields(Text(json, size)).check();
    }
}
