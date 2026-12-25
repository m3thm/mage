#include <mage/assets/CubemapLoader.h>

#include <stdexcept>

namespace mage::CubemapLoader {

    CubemapData loadRGBA8(
        const FacePaths& facePaths,
        TextureEncoding encoding,
        ImageLoader::RowOrder rowOrder
    ) {
        CubemapData result;

        for (std::size_t i = 0; i < facePaths.size(); ++i) {
            result.faces[i] = ImageLoader::loadRGBA8(facePaths[i], encoding, rowOrder);
        }

        if (!result.isValid()) {
            throw std::runtime_error(
                "Invalid cubemap: faces must be square, equal in size, and share one encoding"
            );
        }

        return result;
    }

}