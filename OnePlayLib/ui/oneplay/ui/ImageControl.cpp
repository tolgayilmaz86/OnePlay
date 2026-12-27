/**
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#include <oneplay/Base.h>
#include <oneplay/ui/ImageControl.h>

using namespace OnePlay::Graphics;
using namespace OnePlay::Math;
using namespace OnePlay::Renderer;
using namespace OnePlay::Scenes;

namespace OnePlay::UI {

    //----------------------------------------------------------------------------
    ImageControl::~ImageControl() = default;

    //----------------------------------------------------------------------------
    ImageControlPtr ImageControl::create(const char* id, Theme::Style* style) noexcept {
        auto imageControl = std::make_shared<ImageControl>();
        imageControl->_id = id ? id : "";
        imageControl->initialize("Image", style, nullptr);
        return imageControl;
    }

    //----------------------------------------------------------------------------
    ControlPtr ImageControl::create(Theme::Style* style, Properties* properties) noexcept {
        auto imageControl = std::make_shared<ImageControl>();
        imageControl->initialize("Image", style, properties);
        return imageControl;
    }

    //----------------------------------------------------------------------------
    void ImageControl::initialize(const std::string& typeName, Theme::Style* style, Properties* properties) noexcept {
        Control::initialize(typeName, style, properties);

        if (properties) {
            if (const std::optional<std::string> path = properties->get<FilePath>("path"))
                setImage(*path);

            if (const std::optional<Vector4> region = properties->get<Vector4>("srcRegion"))
                setRegionSrc(region->x, region->y, region->z, region->w);

            if (const std::optional<Vector4> region = properties->get<Vector4>("dstRegion"))
                setRegionDst(region->x, region->y, region->z, region->w);
        }
    }

    //----------------------------------------------------------------------------
    void ImageControl::setImage(const std::string& path) noexcept {
        _batch.reset();
        const Core::Result<TexturePtr> texture = Texture::create(path);
        if (!texture)
            return;  // Logged; the control draws no image.
        _batch = SpriteBatch::create(*texture);
        _tw = 1.0f / (*texture)->getWidth();
        _th = 1.0f / (*texture)->getHeight();

        if (_autoSize != AUTO_SIZE_NONE)
            setDirty(_kDirtyBounds);
    }

    //----------------------------------------------------------------------------
    void ImageControl::setRegionSrc(float x, float y, float width, float height) noexcept {
        _srcRegion.set(x, y, width, height);

        _uvs.u1 = x * _tw;
        _uvs.u2 = (x + width) * _tw;
        _uvs.v1 = 1.0f - (y * _th);
        _uvs.v2 = 1.0f - ((y + height) * _th);
    }

    //----------------------------------------------------------------------------
    unsigned int ImageControl::drawImages(Form* form, const Rectangle& clip) noexcept {
        if (!_batch)
            return 0;

        startBatch(form, _batch.get());

        Vector4 color = Vector4::one();
        color.w *= _opacity;

        if (_dstRegion.isEmpty()) {
            _batch->draw(_viewportBounds.x, _viewportBounds.y, _viewportBounds.width, _viewportBounds.height, _uvs.u1,
                         _uvs.v1, _uvs.u2, _uvs.v2, color, _viewportClipBounds);
        } else {
            _batch->draw(_viewportBounds.x + _dstRegion.x, _viewportBounds.y + _dstRegion.y, _dstRegion.width,
                         _dstRegion.height, _uvs.u1, _uvs.v1, _uvs.u2, _uvs.v2, color, _viewportClipBounds);
        }

        finishBatch(form, _batch.get());

        return 1;
    }

    //----------------------------------------------------------------------------
    void ImageControl::updateBounds() noexcept {
        if (_batch) {
            if (Core::hasFlag(_autoSize, AUTO_SIZE_WIDTH)) {
                setWidthInternal(_batch->getSampler()->getTexture()->getWidth());
            }

            if (Core::hasFlag(_autoSize, AUTO_SIZE_HEIGHT)) {
                setHeightInternal(_batch->getSampler()->getTexture()->getWidth());
            }
        }

        Control::updateBounds();
    }

}  // namespace OnePlay::UI
