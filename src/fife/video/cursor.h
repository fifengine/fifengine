// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef FIFE_CURSOR_H
#define FIFE_CURSOR_H

// Platform specific includes
#include "platform.h"

// Standard C++ library includes
#include <cstdint>
#include <memory>
#include <string>
// 3rd party library includes
#include <SDL3/SDL.h>

// FIFE includes

#include "animation.h"

namespace FIFE
{

    class RenderBackend;
    class TimeManager;

    /** Defines the type of shown cursor
     * native -> default cursor
     * image -> cursor from image pool
     * animation -> cursor from animation pool
     */
    enum MouseCursorType : uint8_t
    {
        CURSOR_NONE,
        CURSOR_NATIVE,
        CURSOR_IMAGE,
        CURSOR_ANIMATION
    };

    /** How the current cursor is rendered to the screen. */
    enum CursorBackend : uint8_t
    {
        CURSOR_BACKEND_NATIVE,
        CURSOR_BACKEND_SOFTWARE
    };

    enum NativeCursor
    {
        // Start on 1000000 to avoid id-clashes with SDL
        NC_ARROW = 1000000, // Standard arrow
        NC_IBEAM,           // I-beam for text selection
        NC_WAIT,            // Hourglass
        NC_CROSS,           // Crosshair
        NC_WAITARROW,       // Small wait cursor (or Wait if not available)
        NC_RESIZENWSE,      // Double arrow pointing northwest and southeast
        NC_RESIZENESW,      // Double arrow pointing northeast and southwest
        NC_RESIZEWE,        // Double arrow pointing west and east
        NC_RESIZENS,        // Double arrow pointing north and south
        NC_RESIZEALL,       // Four-pointed arrow pointing north, south, east, and west
        NC_NO,              // Slashed circle
        NC_HAND             // Hand. Common for links, etc.
    };

    /**  Cursor class manages mouse cursor handling
     */
    class FIFE_API Cursor
    {
        public:
            /** Constructor.
             */
            explicit Cursor(RenderBackend* renderbackend);

            /** Destructor.
             */
            virtual ~Cursor()
            {
                invalidate();
            }

            void invalidate();

            /** draws cursor on screen
             */
            virtual void draw();

            /** Sets the current mouse cursor
             * @param cursor_id For native cursors, this is the resource id to native cursor, or one of the values in
             * NativeCursor
             */
            void set(uint32_t cursor_id = 0);

            /** Sets the current mouse cursor type to image
             * @param image ImagePtr to a image used for the cursor
             */
            void set(ImagePtr const & image);

            /** Sets the current mouse cursor type to animation
             * @param anim AnimationPtr to a loaded animation used for the cursor
             */
            void set(AnimationPtr const & anim);

            /** Sets the current mouse cursor type to image and its hotspot atomically.
             * @param image ImagePtr to a image used for the cursor
             * @param hotspot_x X coordinate of the hotspot, in image pixels
             * @param hotspot_y Y coordinate of the hotspot, in image pixels
             * @throws InvalidArgument if the hotspot lies outside the image
             */
            void set(ImagePtr const & image, int32_t hotspot_x, int32_t hotspot_y);

            /** Sets the current mouse cursor to the image resource with the given
             * name and its hotspot atomically.
             *
             * Multi-resolution variants are resolved from the base name with the
             * `@2x`/`@3x` suffix convention. The hotspot is always expressed in
             * base-image pixels; the variant factor is applied internally, and the
             * render scale becomes scale / factor so the on-screen size stays
             * base_size * scale.
             *
             * @param name Name of the base image resource
             * @param hotspot_x X coordinate of the hotspot, in base-image pixels
             * @param hotspot_y Y coordinate of the hotspot, in base-image pixels
             * @throws InvalidArgument if the hotspot lies outside the base image
             */
            void set(std::string const & name, int32_t hotspot_x, int32_t hotspot_y);

            /** Sets the current mouse cursor type to animation and its hotspot atomically.
             * The hotspot is validated against the smallest animation frame.
             * @param anim AnimationPtr to a loaded animation used for the cursor
             * @param hotspot_x X coordinate of the hotspot, in image pixels
             * @param hotspot_y Y coordinate of the hotspot, in image pixels
             * @throws InvalidArgument if the hotspot lies outside the smallest frame
             */
            void set(AnimationPtr const & anim, int32_t hotspot_x, int32_t hotspot_y);

            /** Sets an explicit hotspot for the current cursor image or animation.
             * @throws InvalidArgument if the hotspot lies outside the image
             */
            void setHotspot(int32_t x, int32_t y);

            /** Removes the explicit hotspot, restoring the legacy image-shift fallback.
             */
            void clearHotspot();

            /** Returns whether an explicit hotspot has been set.
             */
            bool hasHotspot() const;

            /** Returns the explicit hotspot. Both values are 0 when none is set.
             */
            void getHotspot(int32_t* x, int32_t* y) const;

            /** Returns the effective hotspot: the explicit one if set, otherwise the
             * legacy fallback (-xshift, -yshift) of the current image.
             * The result is always in base-image pixels, even when a
             * multi-resolution variant is loaded internally.
             */
            void getEffectiveHotspot(int32_t* x, int32_t* y) const;

            /** Sets the current drag image cursor
             * @param image ImagePtr to a image used for the drag
             * @param drag_offset_x X Offset to display image when dragging.
             * @param drag_offset_y Y Offset to display image when dragging.
             * @note to reset the cursors drag call cursor.setDrag(Cursor::CURSOR_NONE, 0, 0)
             */
            void setDrag(ImagePtr const & image, int32_t drag_offset_x = 0, int32_t drag_offset_y = 0);

            /** Sets the current drag animated cursor
             * @param anim AnimationPtr to a loaded animation used for the drag
             * @param drag_offset_x X Offset to display animation when dragging.
             * @param drag_offset_y Y Offset to display animation when dragging.
             * @note to reset the cursors drag call cursor.setDrag(Cursor::CURSOR_NONE, 0, 0)
             */
            void setDrag(AnimationPtr const & anim, int32_t drag_offset_x = 0, int32_t drag_offset_y = 0);

            /** Resets the cursor drag type to CURSOR_NONE
             */
            void resetDrag();

            /** Gets the current mouse cursor type
             */
            MouseCursorType getType() const
            {
                return m_cursor_type;
            }

            /** Gets the current mouse cursor handle
             */
            uint32_t getId() const
            {
                return m_cursor_id;
            }

            /** Gets the current mouse image
             */
            ImagePtr getImage()
            {
                return m_cursor_image;
            }

            /** Gets the current mouse animation
             */
            AnimationPtr getAnimation()
            {
                return m_cursor_animation;
            }

            /** Gets the current mouse cursor type
             */
            MouseCursorType getDragType() const
            {
                return m_drag_type;
            }

            /** Gets the current mouse drag image
             */
            ImagePtr getDragImage()
            {
                return m_cursor_drag_image;
            }

            /** Gets the current mouse drag animation
             */
            AnimationPtr getDragAnimation()
            {
                return m_cursor_drag_animation;
            }

            /** Gets the current mouse x position
             */
            int32_t getX() const
            {
                return m_mx;
            }

            /** Gets the current mouse y position
             */
            int32_t getY() const
            {
                return m_my;
            }

            /** Set the mouse position
             * @param x,y: The new position in screen coordinates
             */
            void setPosition(uint32_t x, uint32_t y);

            /** Get the current mouse position
             */
            void getPosition(int32_t* x, int32_t* y) const;

            /** Enables or disables the native image cursor feature.
             * If enabled, cursors set to an image or an animation will be set using SDL
             * and drawn by the native platform; otherwise they will be drawn by FIFE.
             * This setting has no effect on NativeCursor types which are always native
             * and on the drag cursor which is always drawn by FIFE.
             */
            void setNativeImageCursorEnabled(bool native_image_cursor_enabled);

            /** Returns whether cursors set to an image or an animation are drawn natively.
             * @see setNativeImageCursorEnabled()
             */
            bool isNativeImageCursorEnabled() const;

            /** Sets the cursor scale factor. The value is clamped to [0.5, 4.0].
             * The scale is screen-space only: it is independent of camera zoom and
             * GUI/DPI scale, and the hotspot stays in image pixels.
             */
            void setScale(float scale);

            /** Returns the current cursor scale factor. */
            float getScale() const;

            /** Returns the resolution factor of the currently selected image
             * variant (1.0 for the base image, 2.0 for `@2x`, ...).
             */
            float getImageScaleFactor() const;

            /** Returns how the current cursor is rendered (native or software). */
            CursorBackend getRenderingMode() const;

            /** Returns whether an image cursor is currently installed natively.
             * False while the cursor is drawn in software, and true again after the
             * native image cursor has been reinstalled.
             */
            bool isNativeImageCursorActive() const;

        protected:
            /** Sets the cursor to a native type.
             * @param cursor_id One of the values in NativeCursor
             */
            void setNativeCursor(uint32_t cursor_id);

            /** Sets the SDL cursor to the specified image.
             * Falls back to software cursor on failure.
             * @return false on error, true otherwise
             */
            bool setNativeImageCursor(ImagePtr const & image);

            /** To get some consistancy between platforms, this function checks
             * if cursor_id matches any of the values in NativeCursor, and
             * returns the SDL_SystemCursor.
             * If no match is found, cursor_id is returned.
             *
             * @param cursor_id One of the values in NativeCursor
             */
            static uint32_t getNativeId(uint32_t cursor_id);

        private:
            /** Returns the image currently used for rendering (current animation frame). */
            ImagePtr getCurrentImage() const;

            /** Validates a hotspot against an image, throwing InvalidArgument when out of range. */
            static void validateHotspot(ImagePtr const & image, int32_t x, int32_t y);

            /** Validates a hotspot against the smallest frame of an animation. */
            static void validateHotspot(AnimationPtr const & animation, int32_t x, int32_t y);

            /** Returns true when the current cursor is a multi-frame animation.
             * Multi-frame animations always render in software.
             */
            bool isMultiFrameAnimation() const;

            /** Recomputes the derived rendering mode from the current state. */
            void updateRenderingMode();

            /** Re-probes the remembered base name for the best variant at the
             * current scale and updates the cursor image and image scale factor.
             */
            void applyNamedCursorVariant();

            /** Returns the hotspot in the coordinate space of the loaded image,
             * i.e. the public base-image hotspot multiplied by the variant factor.
             */
            int32_t getRenderHotspotX() const;
            int32_t getRenderHotspotY() const;

            /** Returns the scale applied to the loaded image so that the on-screen
             * size stays base_size * scale regardless of the variant factor.
             */
            float getRenderScale() const;

            /** Drops the cached native cursor source image so the next install rebuilds it. */
            void invalidateNativeCursorImage();

            /** Reinstalls the native cursor for the current image/hotspot/scale when
             * native rendering is possible; otherwise leaves the software path active.
             */
            void refreshNativeCursor();

            /** Installs a newly created SDL cursor and takes ownership of it. */
            bool _installNativeCursor(SDL_Cursor* cursor);

            uint32_t m_cursor_id;
            MouseCursorType m_cursor_type;
            MouseCursorType m_drag_type;

            std::unique_ptr<SDL_Cursor, decltype(&SDL_DestroyCursor)> m_native_cursor;

            ImagePtr m_cursor_image;
            /** Base image behind a remembered multi-resolution variant. Kept so the
             * legacy shift fallback stays in base-image coordinates after
             * clearHotspot(), regardless of which variant is loaded.
             */
            ImagePtr m_variant_base_image;
            ImagePtr m_cursor_drag_image;

            AnimationPtr m_cursor_animation;
            AnimationPtr m_cursor_drag_animation;

            RenderBackend* m_renderbackend;

            uint64_t m_animtime;
            uint64_t m_drag_animtime;

            int32_t m_drag_offset_x;
            int32_t m_drag_offset_y;
            int32_t m_mx;
            int32_t m_my;
            int32_t m_hotspot_x;
            int32_t m_hotspot_y;
            bool m_has_hotspot;
            TimeManager* m_timemanager;

            bool m_invalidated;
            bool m_native_image_cursor_enabled;
            float m_scale;
            float m_image_scale_factor;
            std::string m_cursor_name;
            CursorBackend m_rendering_mode;
            bool m_native_image_cursor_active;
            ImagePtr m_native_cursor_image;
    };

} // namespace FIFE

#endif
