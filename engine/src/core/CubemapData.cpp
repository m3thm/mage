#include <mage/core/CubemapData.h>

namespace mage {

    bool CubemapData::isValid() const {
        const TextureData& first = faces[0];

        if (!first.isValid() || first.width != first.height) {
            return false;
        }

        for (std::size_t i = 1; i < faces.size(); ++i) {
            const TextureData& current = faces[i];

            if (!current.isValid() ||
                current.width != first.width ||
                current.height != first.height ||
                current.encoding != first.encoding) {
                return false;
            }
        }

        return true;
    }

    int CubemapData::faceSize() const {
        return isValid() ? faces[0].width : 0;
    }

    TextureEncoding CubemapData::encoding() const {
        return isValid() ? faces[0].encoding : TextureEncoding::Linear;
    }

}