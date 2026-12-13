#pragma once

#include "mage/gfx/Shader.h"
#include "mage/gfx/Texture.h"
#include <string>
#include <cassert>
#include <cmath>

namespace mage {
    class Material {
    public:
        Material(const Texture& diffuse, const Texture& specular, float shininess = 32.0f) : m_Diffuse(&diffuse), m_Specular(&specular), m_Shininess(shininess)
        {
            assert(diffuse.isValid());
            assert(specular.isValid());
            assert(std::isfinite(shininess) && shininess > 0.0f);
        }

        void upload(const Shader& shader, const std::string& name) const {
            m_Diffuse->bind(0);
            m_Specular->bind(1);

            shader.setInt(name + ".diffuse", 0);
            shader.setInt(name + ".specular", 1);
            shader.setFloat(name + ".shininess", m_Shininess);
        }

    private:
        // Non-owning texture references.
        const Texture* m_Diffuse;
        const Texture* m_Specular;

        float m_Shininess;
    };
}