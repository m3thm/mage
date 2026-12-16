#pragma once

#include <mage/gfx/ShaderProgram.h>
#include <mage/gfx/GpuTexture.h>
#include <string>
#include <cassert>
#include <cmath>

namespace mage {
    class LegacyMaterial {
    public:
        LegacyMaterial(const GpuTexture& diffuse, const GpuTexture& specular, float shininess = 32.0f) : m_Diffuse(&diffuse), m_Specular(&specular), m_Shininess(shininess)
        {
            assert(diffuse.isValid());
            assert(specular.isValid());
            assert(std::isfinite(shininess) && shininess > 0.0f);
        }

        void upload(const ShaderProgram& shader, const std::string& name) const {
            m_Diffuse->bindToUnit(0);
            m_Specular->bindToUnit(1);

            shader.write(name + ".diffuse", 0);
            shader.write(name + ".specular", 1);
            shader.write(name + ".shininess", m_Shininess);
        }

    private:
        // Non-owning texture references.
        const GpuTexture* m_Diffuse;
        const GpuTexture* m_Specular;

        float m_Shininess;
    };
}