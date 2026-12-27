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
#pragma once

#include <oneplay/Base.h>
#include <oneplay/graphics/Image.h>
#include <oneplay/graphics/Rectangle.h>
#include <oneplay/graphics/SpriteBatch.h>
#include <oneplay/ui/Control.h>
#include <oneplay/ui/Theme.h>

namespace OnePlay::UI {

    class ImageControl;

    /** Shared pointer type for ImageControl. */
    using ImageControlPtr = std::shared_ptr<ImageControl>;

    /**
     * Defines an image control.
     *
     * This allows forms to display seperate images from arbitrary files not specified in the theme.
     */
    class ImageControl : public Control {
        friend class Container;
        friend class ControlFactory;

    public:
        /**
         * Creates a new ImageControl.
         *
         * @param id The image control ID.
         * @param style The image control style (optional).
         *
         * @return The new image control.
         */
        [[nodiscard]] static ImageControlPtr create(const char* id, Theme::Style* style = nullptr) noexcept;

        /**
         * Gets the type name of this class.
         *
         * Child controls should override this function to return the correct type name.
         *
         * @return The type name of this class: "ImageControl"
         */
        std::string_view getTypeName() const noexcept override {
            return "ImageControl";
        };

        /** @copydoc Control::isKindOf */
        [[nodiscard]] bool isKindOf(Core::TypeId type) const noexcept override {
            return type == Core::typeId<ImageControl>() || Control::isKindOf(type);
        }

        /**
         * Set the path of the image for this ImageControl to display.
         *
         * @param path The path to the image.
         */
        void setImage(const std::string& path) noexcept;

        /**
         * Set the source region of this ImageControl.  This is the region of the file,
         * in pixels, to use when drawing.
         *
         * @param x The x coordinate of the source region.
         * @param y The y coordinate of the source region.
         * @param width The width of the source region.
         * @param height The height of the source region.
         */
        void setRegionSrc(float x, float y, float width, float height) noexcept;

        /**
         * Set the source region of this ImageControl.  This is the region of the file,
         * in pixels, to use when drawing.
         *
         * @param region The new source region.
         */
        void setRegionSrc(const Graphics::Rectangle& region) noexcept {
            setRegionSrc(region.x, region.y, region.width, region.height);
        }

        /**
         * Get the source region of this ImageControl.
         *
         * @return The source region of this ImageControl.
         */
        const Graphics::Rectangle& getRegionSrc() const noexcept {
            return _srcRegion;
        }

        /**
         * Sets the destination region of this ImageControl.  This is the region
         * within the control's viewport to draw the image.
         *
         * @param x The x coordinate of the destination region.
         * @param y The y coordinate of the destination region.
         * @param width The width of the destination region.
         * @param height The height of the destination region.
         */
        void setRegionDst(float x, float y, float width, float height) noexcept {
            _dstRegion.set(x, y, width, height);
        }

        /**
         * Sets the destination region of this ImageControl.  This is the region
         * within the control's viewport to draw the image.
         *
         * @param region The new destination region.
         */
        void setRegionDst(const Graphics::Rectangle& region) noexcept {
            setRegionDst(region.x, region.y, region.width, region.height);
        }

        /**
         * Get the destination region of this ImageControl.
         *
         * @return The destination region of this ImageControl.
         */
        const Graphics::Rectangle& getRegionDst() const noexcept {
            return _dstRegion;
        }

        /**
         * Constructs an empty image control. Use create() or a .form file to make one.
         */
        ImageControl() = default;

        /**
         * Destroys the image control.
         */
        ~ImageControl() override;

    protected:
        /**
         * Creates a new ImageControl.
         *
         * @param style The control's custom style.
         * @param properties A properties object containing a definition of the ImageControl (optional).
         *
         * @return The new ImageControl as a shared_ptr.
         *
         */
        [[nodiscard]] static ControlPtr create(Theme::Style* style, Scenes::Properties* properties = nullptr) noexcept;

        /**
         * Initializes the control: its style, and the image and regions its properties name.
         *
         * @param typeName The control's type name.
         * @param style The control's style.
         * @param properties The control's properties; nullptr for none.
         */
        void initialize(const std::string& typeName, Theme::Style* style,
                        Scenes::Properties* properties) noexcept override;

        /**
         * @see Control::drawImages
         */
        [[nodiscard]] unsigned int drawImages(Form* form, const Graphics::Rectangle& clip) noexcept override;

        /**
         * @see Control::updateBounds
         */
        void updateBounds() noexcept override;

    private:
        ImageControl(const ImageControl& copy) noexcept;

        // Source region.
        Graphics::Rectangle _srcRegion{Graphics::Rectangle::empty()};
        // Destination region.
        Graphics::Rectangle _dstRegion{Graphics::Rectangle::empty()};
        std::unique_ptr<Graphics::SpriteBatch> _batch;

        // One over texture width and height, for use when calculating UVs from a new source region.
        float _tw{0.0f};
        float _th{0.0f};

        // Calculated UVs.
        Theme::UVs _uvs{Theme::UVs::full()};
    };

}  // namespace OnePlay::UI
