// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Corresponding header include
#include "cursor.h"

// Standard C++ library includes
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <format>
#include <limits>
#include <string>
#include <utility>

// 3rd party library includes
#include <SDL3/SDL.h>

// FIFE includes
#include "animation.h"
#include "image.h"
#include "renderbackend.h"
#include "util/base/exception.h"
#include "util/log/logger.h"
#include "util/structures/rect.h"
#include "util/time/sdltimecompat.h"
#include "util/time/timemanager.h"
#include "vfs/vfs.h"
#include "video/imagemanager.h"

namespace FIFE
{
    namespace
    {
        [[maybe_unused]] Logger& _log()
        {
            static Logger log(LM_CURSOR);
            return log;
        }

        void ensureLoaded(ImagePtr const & image)
        {
            if (image && image->getState() == IResource::RES_NOT_LOADED) {
                image->load();
            }
        }

        // Multi-resolution cursor variants use a `@2x`/`@3x` suffix on the base
        // image name. The factor is a resolution multiplier, not an additional
        // scale: the on-screen size is always base_size * scale and the factor
        // only selects a sharper source image.
        constexpr std::array<float, 3> kCursorVariantFactors{1.0F, 2.0F, 3.0F};

        std::string cursorVariantName(std::string const & base, float factor)
        {
            if (factor == 1.0F) {
                return base;
            }
            // The suffix goes before the extension: cursor.png -> cursor@2x.png.
            std::string const suffix           = std::format("@{}x", static_cast<int>(factor));
            std::string::size_type const slash = base.find_last_of("/\\");
            std::string::size_type const dot   = base.find_last_of('.');
            if (dot != std::string::npos && (slash == std::string::npos || dot > slash)) {
                return base.substr(0, dot) + suffix + base.substr(dot);
            }
            return base + suffix;
        }

        bool cursorImageSourceExists(std::string const & name)
        {
            if (ImageManager::instance()->exists(name)) {
                return true;
            }
            // ImageManager::exists() only knows about resources already loaded
            // into the pool, so also consult the VFS for files on disk.
            return DynamicSingleton<VFS>::exists() && VFS::instance()->exists(name);
        }
    } // namespace

    Cursor::Cursor(RenderBackend* renderbackend) :
        m_cursor_id(NC_ARROW),
        m_cursor_type(CURSOR_NATIVE),
        m_drag_type(CURSOR_NONE),
        m_native_cursor(nullptr, &SDL_DestroyCursor),
        m_renderbackend(renderbackend),
        m_animtime(0),
        m_drag_animtime(0),
        m_drag_offset_x(0),
        m_drag_offset_y(0),
        m_mx(0),
        m_my(0),
        m_hotspot_x(0),
        m_hotspot_y(0),
        m_has_hotspot(false),
        m_timemanager(TimeManager::instance()),
        m_invalidated(false),
        m_native_image_cursor_enabled(false),
        m_scale(1.0F),
        m_image_scale_factor(1.0F),
        m_rendering_mode(CURSOR_BACKEND_NATIVE),
        m_native_image_cursor_active(false)
    {
        assert(m_timemanager);
        set(m_cursor_id);
    }

    void Cursor::set(uint32_t cursor_id)
    {
        m_cursor_type = CURSOR_NATIVE;
        m_cursor_id   = cursor_id;
        m_cursor_name.clear();
        m_variant_base_image.reset();
        m_image_scale_factor = 1.0F;

        if (!SDL_CursorVisible()) {
            SDL_PumpEvents();
        }
        setNativeCursor(cursor_id);

        m_cursor_image.reset();
        m_cursor_animation.reset();
        clearHotspot();
        updateRenderingMode();
    }

    void Cursor::set(ImagePtr const & image)
    {
        assert(image);

        m_cursor_image = image;
        m_cursor_animation.reset();
        m_cursor_type = CURSOR_IMAGE;
        m_cursor_id   = NC_ARROW;
        m_cursor_name.clear();
        m_variant_base_image.reset();
        m_image_scale_factor = 1.0F;

        clearHotspot();
        refreshNativeCursor();

        if (m_rendering_mode == CURSOR_BACKEND_NATIVE) {
            if (!SDL_CursorVisible()) {
                SDL_PumpEvents();
            }
        } else if (SDL_CursorVisible()) {
            SDL_PumpEvents();
        }
    }

    void Cursor::set(AnimationPtr const & anim)
    {
        assert(anim);

        m_cursor_animation = anim;
        m_cursor_image.reset();
        m_cursor_type = CURSOR_ANIMATION;
        m_cursor_id   = NC_ARROW;
        m_animtime    = m_timemanager->now64();
        m_cursor_name.clear();
        m_variant_base_image.reset();
        m_image_scale_factor = 1.0F;

        clearHotspot();
        refreshNativeCursor();

        if (m_rendering_mode == CURSOR_BACKEND_NATIVE) {
            if (!SDL_CursorVisible()) {
                SDL_PumpEvents();
            }
        } else if (SDL_CursorVisible()) {
            SDL_PumpEvents();
        }
    }

    void Cursor::set(ImagePtr const & image, int32_t hotspot_x, int32_t hotspot_y)
    {
        // Validate before touching any state so an invalid hotspot leaves the cursor unchanged.
        validateHotspot(image, hotspot_x, hotspot_y);

        m_cursor_image = image;
        m_cursor_animation.reset();
        m_cursor_type = CURSOR_IMAGE;
        m_cursor_id   = NC_ARROW;
        m_cursor_name.clear();
        m_variant_base_image.reset();
        m_image_scale_factor = 1.0F;

        m_hotspot_x   = hotspot_x;
        m_hotspot_y   = hotspot_y;
        m_has_hotspot = true;

        invalidateNativeCursorImage();
        refreshNativeCursor();

        if (m_rendering_mode == CURSOR_BACKEND_NATIVE) {
            if (!SDL_CursorVisible()) {
                SDL_PumpEvents();
            }
        } else if (SDL_CursorVisible()) {
            SDL_PumpEvents();
        }
    }

    void Cursor::set(AnimationPtr const & anim, int32_t hotspot_x, int32_t hotspot_y)
    {
        // Validate before touching any state so an invalid hotspot leaves the cursor unchanged.
        validateHotspot(anim, hotspot_x, hotspot_y);

        m_cursor_animation = anim;
        m_cursor_image.reset();
        m_cursor_type = CURSOR_ANIMATION;
        m_cursor_id   = NC_ARROW;
        m_animtime    = m_timemanager->now64();
        m_cursor_name.clear();
        m_variant_base_image.reset();
        m_image_scale_factor = 1.0F;

        m_hotspot_x   = hotspot_x;
        m_hotspot_y   = hotspot_y;
        m_has_hotspot = true;

        invalidateNativeCursorImage();
        refreshNativeCursor();

        if (m_rendering_mode == CURSOR_BACKEND_NATIVE) {
            if (!SDL_CursorVisible()) {
                SDL_PumpEvents();
            }
        } else if (SDL_CursorVisible()) {
            SDL_PumpEvents();
        }
    }

    void Cursor::set(std::string const & name, int32_t hotspot_x, int32_t hotspot_y)
    {
        // Load the base image first: the public hotspot is always validated in
        // base-image coordinates, independently of the variant chosen later.
        ImagePtr const base = ImageManager::instance()->load(name);
        validateHotspot(base, hotspot_x, hotspot_y);

        m_cursor_name        = name;
        m_variant_base_image = base;
        m_cursor_animation.reset();
        m_cursor_type = CURSOR_IMAGE;
        m_cursor_id   = NC_ARROW;

        // Keep the base-image hotspot. applyNamedCursorVariant() multiplies it by
        // the variant factor internally when rendering.
        m_hotspot_x   = hotspot_x;
        m_hotspot_y   = hotspot_y;
        m_has_hotspot = true;

        applyNamedCursorVariant();
        invalidateNativeCursorImage();
        refreshNativeCursor();

        if (m_rendering_mode == CURSOR_BACKEND_NATIVE) {
            if (!SDL_CursorVisible()) {
                SDL_PumpEvents();
            }
        } else if (SDL_CursorVisible()) {
            SDL_PumpEvents();
        }
    }

    void Cursor::setHotspot(int32_t x, int32_t y)
    {
        if (m_cursor_type == CURSOR_IMAGE) {
            // The public hotspot is in base-image pixels; the loaded variant may be
            // larger, so validating against it would accept out-of-range hotspots.
            ImagePtr const image = m_variant_base_image ? m_variant_base_image : m_cursor_image;
            if (image) {
                validateHotspot(image, x, y);
            }
        } else if (m_cursor_type == CURSOR_ANIMATION && m_cursor_animation) {
            validateHotspot(m_cursor_animation, x, y);
        }

        m_hotspot_x   = x;
        m_hotspot_y   = y;
        m_has_hotspot = true;

        invalidateNativeCursorImage();
        refreshNativeCursor();
    }

    void Cursor::clearHotspot()
    {
        m_hotspot_x   = 0;
        m_hotspot_y   = 0;
        m_has_hotspot = false;

        invalidateNativeCursorImage();
        updateRenderingMode();
    }

    void Cursor::setScale(float scale)
    {
        if (!std::isfinite(scale)) {
            // NaN (or infinity) cannot be clamped meaningfully and would poison
            // the render scale, lround() and SDL surface sizes; keep the old value.
            return;
        }
        m_scale = std::clamp(scale, 0.5F, 4.0F);

        // Re-probe the remembered variant name. The public hotspot stays in
        // base-image coordinates; the variant factor is applied internally.
        applyNamedCursorVariant();

        invalidateNativeCursorImage();
        refreshNativeCursor();
    }

    float Cursor::getScale() const
    {
        return m_scale;
    }

    float Cursor::getImageScaleFactor() const
    {
        return m_image_scale_factor;
    }

    void Cursor::applyNamedCursorVariant()
    {
        if (m_cursor_name.empty()) {
            m_image_scale_factor = 1.0F;
            return;
        }

        // Pick the smallest available variant whose resolution covers the
        // requested scale; if the scale exceeds every variant, keep the best
        // available one and let the render scale absorb the remainder.
        float factor       = 1.0F;
        std::string chosen = m_cursor_name;
        for (float const candidate : kCursorVariantFactors) {
            std::string const candidate_name = cursorVariantName(m_cursor_name, candidate);
            if (!cursorImageSourceExists(candidate_name)) {
                continue;
            }
            factor = candidate;
            chosen = candidate_name;
            if (candidate >= m_scale) {
                break;
            }
        }

        m_image_scale_factor = factor;
        m_cursor_image       = ImageManager::instance()->load(chosen);
    }

    float Cursor::getRenderScale() const
    {
        // The loaded image is already `factor` times larger than the base, so
        // scale it by scale / factor: on-screen size is base_size * scale.
        return m_scale / m_image_scale_factor;
    }

    int32_t Cursor::getRenderHotspotX() const
    {
        int32_t x = 0;
        int32_t y = 0;
        getEffectiveHotspot(&x, &y);
        // The hotspot is public in base-image pixels; the loaded variant needs it
        // in its own (larger) pixel space.
        return static_cast<int32_t>(std::lround(static_cast<float>(x) * m_image_scale_factor));
    }

    int32_t Cursor::getRenderHotspotY() const
    {
        int32_t x = 0;
        int32_t y = 0;
        getEffectiveHotspot(&x, &y);
        return static_cast<int32_t>(std::lround(static_cast<float>(y) * m_image_scale_factor));
    }

    CursorBackend Cursor::getRenderingMode() const
    {
        return m_rendering_mode;
    }

    bool Cursor::isNativeImageCursorActive() const
    {
        return m_native_image_cursor_active;
    }

    bool Cursor::hasHotspot() const
    {
        return m_has_hotspot;
    }

    void Cursor::getHotspot(int32_t* x, int32_t* y) const
    {
        if (m_has_hotspot) {
            *x = m_hotspot_x;
            *y = m_hotspot_y;
        } else {
            *x = 0;
            *y = 0;
        }
    }

    void Cursor::getEffectiveHotspot(int32_t* x, int32_t* y) const
    {
        if (m_has_hotspot) {
            *x = m_hotspot_x;
            *y = m_hotspot_y;
            return;
        }

        // The fallback must stay in base-image coordinates: when a variant is
        // loaded, m_cursor_image is the sharpened image, whose shifts are not
        // comparable with the public hotspot space.
        ImagePtr const image = m_variant_base_image ? m_variant_base_image : getCurrentImage();
        if (image) {
            *x = -image->getXShift();
            *y = -image->getYShift();
            return;
        }

        *x = 0;
        *y = 0;
    }

    ImagePtr Cursor::getCurrentImage() const
    {
        if (m_cursor_type == CURSOR_IMAGE) {
            return m_cursor_image;
        }
        if (m_cursor_type == CURSOR_ANIMATION && m_cursor_animation) {
            uint64_t const elapsed  = m_timemanager->now64() - m_animtime;
            uint64_t const duration = SDLTimeCompat::fromLegacy32Ticks(m_cursor_animation->getDuration());
            uint64_t const animtime = duration == 0 ? 0 : elapsed % duration;
            return m_cursor_animation->getFrameByTimestamp64(animtime);
        }
        return nullptr;
    }

    bool Cursor::isMultiFrameAnimation() const
    {
        return m_cursor_type == CURSOR_ANIMATION && m_cursor_animation && m_cursor_animation->getFrameCount() > 1;
    }

    void Cursor::updateRenderingMode()
    {
        bool const native =
            m_cursor_type == CURSOR_NATIVE || (m_native_image_cursor_enabled && !isMultiFrameAnimation() &&
                                               (m_cursor_type == CURSOR_IMAGE || m_cursor_type == CURSOR_ANIMATION));
        m_rendering_mode = native ? CURSOR_BACKEND_NATIVE : CURSOR_BACKEND_SOFTWARE;
    }

    void Cursor::invalidateNativeCursorImage()
    {
        m_native_cursor_image.reset();
    }

    void Cursor::refreshNativeCursor()
    {
        updateRenderingMode();
        if (m_rendering_mode == CURSOR_BACKEND_NATIVE) {
            if (m_cursor_type == CURSOR_NATIVE) {
                return;
            }
            ImagePtr const image = getCurrentImage();
            if (image) {
                setNativeImageCursor(image);
            }
            updateRenderingMode();
            return;
        }

        if (m_native_image_cursor_active) {
            // Leaving native image rendering: release the image cursor and restore the
            // default system cursor so it is not left visible above the software cursor.
            m_native_image_cursor_active = false;
            m_native_cursor_image.reset();
            setNativeCursor(NC_ARROW);
        }
    }

    bool Cursor::_installNativeCursor(SDL_Cursor* cursor)
    {
        if (cursor == nullptr) {
            return false;
        }
        if (!SDL_SetCursor(cursor)) {
            SDL_DestroyCursor(cursor);
            return false;
        }
        m_native_cursor.reset(cursor);
        return true;
    }

    /* static */ void Cursor::validateHotspot(ImagePtr const & image, int32_t x, int32_t y)
    {
        if (!image) {
            throw InvalidArgument("Cursor image is null");
        }
        ensureLoaded(image);
        uint32_t const width  = image->getWidth();
        uint32_t const height = image->getHeight();
        if (x < 0 || y < 0 || std::cmp_greater_equal(x, width) || std::cmp_greater_equal(y, height)) {
            throw InvalidArgument(
                std::format("Cursor hotspot ({}, {}) is outside the {}x{} cursor image", x, y, width, height));
        }
    }

    /* static */ void Cursor::validateHotspot(AnimationPtr const & animation, int32_t x, int32_t y)
    {
        if (!animation) {
            throw InvalidArgument("Cursor animation is null");
        }
        uint32_t const count = animation->getFrameCount();
        uint32_t min_width   = std::numeric_limits<uint32_t>::max();
        uint32_t min_height  = std::numeric_limits<uint32_t>::max();
        if (count == 0) {
            min_width  = 0;
            min_height = 0;
        }
        for (uint32_t i = 0; i < count; ++i) {
            ImagePtr const frame = animation->getFrame(static_cast<int32_t>(i));
            ensureLoaded(frame);
            min_width  = std::min(min_width, frame->getWidth());
            min_height = std::min(min_height, frame->getHeight());
        }
        if (x < 0 || y < 0 || std::cmp_greater_equal(x, min_width) || std::cmp_greater_equal(y, min_height)) {
            throw InvalidArgument(
                std::format(
                    "Cursor hotspot ({}, {}) is outside the smallest animation frame {}x{}",
                    x,
                    y,
                    min_width,
                    min_height));
        }
    }

    void Cursor::setDrag(ImagePtr const & image, int32_t drag_offset_x, int32_t drag_offset_y)
    {
        assert(image);

        m_cursor_drag_image = image;
        m_drag_type         = CURSOR_IMAGE;
        m_drag_offset_x     = drag_offset_x;
        m_drag_offset_y     = drag_offset_y;

        m_cursor_drag_animation.reset();
    }

    void Cursor::setDrag(AnimationPtr const & anim, int32_t drag_offset_x, int32_t drag_offset_y)
    {
        assert(anim);

        m_cursor_drag_animation = anim;
        m_drag_type             = CURSOR_ANIMATION;
        m_drag_offset_x         = drag_offset_x;
        m_drag_offset_y         = drag_offset_y;

        m_drag_animtime = m_timemanager->now64();

        m_cursor_drag_image.reset();
    }

    void Cursor::resetDrag()
    {
        m_drag_type = CURSOR_NONE;

        m_drag_animtime = 0;
        m_drag_offset_x = 0;
        m_drag_offset_y = 0;

        m_cursor_drag_animation.reset();
        m_cursor_drag_image.reset();
    }

    void Cursor::setPosition(uint32_t x, uint32_t y)
    {
        assert(x <= static_cast<uint32_t>(std::numeric_limits<int32_t>::max()));
        assert(y <= static_cast<uint32_t>(std::numeric_limits<int32_t>::max()));
        m_mx                     = static_cast<int32_t>(x);
        m_my                     = static_cast<int32_t>(y);
        SDL_Window* const window = RenderBackend::exists() ? RenderBackend::instance()->getWindow() : nullptr;
        if (window != nullptr) {
            SDL_WarpMouseInWindow(window, static_cast<float>(m_mx), static_cast<float>(m_my));
        }
    }

    void Cursor::getPosition(int32_t* x, int32_t* y) const
    {
        *x = m_mx;
        *y = m_my;
    }

    void Cursor::invalidate()
    {
        if (m_native_cursor) {
            m_native_cursor.reset();
            m_native_cursor_image.reset();
            m_native_image_cursor_active = false;

            m_invalidated = true;
        }
    }

    void Cursor::draw()
    {
        if (m_invalidated) {
            if (m_cursor_type == CURSOR_NATIVE) {
                set(m_cursor_id);
            } else if (m_native_image_cursor_enabled) {
                // Rebuild preserving the current hotspot and scale.
                invalidateNativeCursorImage();
                refreshNativeCursor();
            }

            m_invalidated = false;
        }

        float mx_float = 0.0F;
        float my_float = 0.0F;
        SDL_GetMouseState(&mx_float, &my_float);
        // SDL_GetMouseState() (like SDL mouse events and SDL_WarpMouseInWindow) reports
        // window coordinates in points, while the clip rect pushed below is in renderer
        // pixels unless logical presentation is enabled; FIFE's camera/window sizes are
        // points. The spaces coincide at DPI scale 1 and differ only on HiDPI displays
        // (pre-existing). Scale is a dimensionless multiplier applied to both the hotspot
        // offset and the image size, so it is identical in either space.
        m_mx = static_cast<int32_t>(mx_float);
        m_my = static_cast<int32_t>(my_float);
        if ((m_cursor_type == CURSOR_NATIVE) && (m_drag_type == CURSOR_NONE)) {
            return;
        }

        // render possible drag image
        ImagePtr img;
        if (m_drag_type == CURSOR_IMAGE) {
            img = m_cursor_drag_image;
        } else if (m_drag_type == CURSOR_ANIMATION) {
            uint64_t const elapsed = m_timemanager->now64() - m_drag_animtime;
            uint64_t const animtime =
                elapsed % SDLTimeCompat::fromLegacy32Ticks(m_cursor_drag_animation->getDuration());
            img = m_cursor_drag_animation->getFrameByTimestamp64(animtime);
        }

        if (img) {
            uint32_t const dragWidth  = img->getWidth();
            uint32_t const dragHeight = img->getHeight();
            assert(dragWidth <= static_cast<uint32_t>(std::numeric_limits<int32_t>::max()));
            assert(dragHeight <= static_cast<uint32_t>(std::numeric_limits<int32_t>::max()));
            Rect const area(
                m_mx + m_drag_offset_x + img->getXShift(),
                m_my + m_drag_offset_y + img->getYShift(),
                static_cast<int32_t>(dragWidth),
                static_cast<int32_t>(dragHeight));
            m_renderbackend->pushClipArea(area, false);
            img->render(area);
            m_renderbackend->renderVertexArrays();
            m_renderbackend->popClipArea();
        }

        ImagePtr img2;
        // render possible cursor image
        if (m_cursor_type == CURSOR_IMAGE) {
            img2 = m_cursor_image;
        } else if (m_cursor_type == CURSOR_ANIMATION) {
            uint64_t const elapsed  = m_timemanager->now64() - m_animtime;
            uint64_t const animtime = elapsed % SDLTimeCompat::fromLegacy32Ticks(m_cursor_animation->getDuration());
            img2                    = m_cursor_animation->getFrameByTimestamp64(animtime);
        }

        if (img2) {
            if (m_rendering_mode == CURSOR_BACKEND_NATIVE) {
                setNativeImageCursor(img2);
            } else {
                // Scale is screen-space only. getRenderScale() already divides out
                // the variant factor, so the destination size is base_size * scale,
                // and the render hotspot is the base hotspot in variant pixels.
                // Destination-rect scaling keeps the engine's nearest-filtering
                // setting for pixel-art cursors.
                float const renderScale = getRenderScale();
                int32_t const cursorWidth =
                    std::max(1, static_cast<int32_t>(std::lround(static_cast<float>(img2->getWidth()) * renderScale)));
                int32_t const cursorHeight =
                    std::max(1, static_cast<int32_t>(std::lround(static_cast<float>(img2->getHeight()) * renderScale)));
                int32_t const offsetX =
                    static_cast<int32_t>(std::floor(static_cast<float>(getRenderHotspotX()) * renderScale));
                int32_t const offsetY =
                    static_cast<int32_t>(std::floor(static_cast<float>(getRenderHotspotY()) * renderScale));

                Rect const area(m_mx - offsetX, m_my - offsetY, cursorWidth, cursorHeight);
                m_renderbackend->pushClipArea(area, false);
                img2->render(area);
                m_renderbackend->renderVertexArrays();
                m_renderbackend->popClipArea();
            }
        }
    }

    /* static */ uint32_t Cursor::getNativeId(uint32_t cursor_id)
    {
        switch (cursor_id) {
        case NC_ARROW:
            return SDL_SYSTEM_CURSOR_DEFAULT;
        case NC_IBEAM:
            return SDL_SYSTEM_CURSOR_TEXT;
        case NC_WAIT:
            return SDL_SYSTEM_CURSOR_WAIT;
        case NC_CROSS:
            return SDL_SYSTEM_CURSOR_CROSSHAIR;
        case NC_WAITARROW:
            return SDL_SYSTEM_CURSOR_PROGRESS;
        case NC_RESIZENWSE:
            return SDL_SYSTEM_CURSOR_NWSE_RESIZE;
        case NC_RESIZENESW:
            return SDL_SYSTEM_CURSOR_NESW_RESIZE;
        case NC_RESIZEWE:
            return SDL_SYSTEM_CURSOR_EW_RESIZE;
        case NC_RESIZENS:
            return SDL_SYSTEM_CURSOR_NS_RESIZE;
        case NC_RESIZEALL:
            return SDL_SYSTEM_CURSOR_MOVE;
        case NC_NO:
            return SDL_SYSTEM_CURSOR_NOT_ALLOWED;
        case NC_HAND:
            return SDL_SYSTEM_CURSOR_POINTER;
        default:
            return cursor_id;
        }
    }

    void Cursor::setNativeCursor(uint32_t cursor_id)
    {
        cursor_id          = getNativeId(cursor_id);
        SDL_Cursor* cursor = SDL_CreateSystemCursor(static_cast<SDL_SystemCursor>(cursor_id));
        if (!_installNativeCursor(cursor)) {
            // FL_WARN(_log(), "No cursor matching cursor_id was found.");
            return;
        }
        m_native_image_cursor_active = false;
    }

    bool Cursor::setNativeImageCursor(ImagePtr const & image)
    {
        if (image == m_native_cursor_image) {
            // we're already using this image at this hotspot and scale
            return true;
        }
        ensureLoaded(image);

        // SDL only accepts whole surfaces here so if this image uses a shared surface
        // we need to prepare a temporary surface with just the relevant part
        ImagePtr temp_image = image;
        if (image->isSharedImage()) {
            temp_image = ImageManager::instance()->create();
            temp_image->copySubimage(0, 0, image);
        }

        SDL_Surface* source        = temp_image->getSurface();
        SDL_Surface* scaled        = nullptr;
        SDL_Surface* cursorSurface = source;
        float const renderScale    = getRenderScale();
        if (renderScale != 1.0F) {
            int const width  = std::max(1, static_cast<int>(std::lround(static_cast<float>(source->w) * renderScale)));
            int const height = std::max(1, static_cast<int>(std::lround(static_cast<float>(source->h) * renderScale)));
            scaled           = SDL_CreateSurface(width, height, source->format);
            if (scaled != nullptr) {
                SDL_SetSurfaceBlendMode(scaled, SDL_BLENDMODE_NONE);
                if (SDL_BlitSurfaceScaled(source, nullptr, scaled, nullptr, SDL_SCALEMODE_NEAREST)) {
                    cursorSurface = scaled;
                } else {
                    SDL_DestroySurface(scaled);
                    scaled = nullptr;
                }
            }
            if (scaled == nullptr) {
                // Could not build the scaled surface; keep the software path so the
                // cursor is still drawn at the requested scale.
                if (image->isSharedImage()) {
                    ImageManager::instance()->remove(temp_image);
                }
                m_native_image_cursor_enabled = false;
                updateRenderingMode();
                return false;
            }
        }

        int const native_hotspot_x =
            static_cast<int>(std::floor(static_cast<float>(getRenderHotspotX()) * renderScale));
        int const native_hotspot_y =
            static_cast<int>(std::floor(static_cast<float>(getRenderHotspotY()) * renderScale));

        SDL_Cursor* cursor = SDL_CreateColorCursor(cursorSurface, native_hotspot_x, native_hotspot_y);
        if (scaled != nullptr) {
            SDL_DestroySurface(scaled);
        }
        if (image->isSharedImage()) {
            ImageManager::instance()->remove(temp_image);
        }
        if (!_installNativeCursor(cursor)) {
            // FL_WARN(
            // _log(), std::format("SDL_CreateColorCursor: \"{}\". Falling back to software cursor.", SDL_GetError()));
            m_native_image_cursor_enabled = false;
            updateRenderingMode();
            return false;
        }
        m_native_cursor_image        = image;
        m_native_image_cursor_active = true;
        updateRenderingMode();
        return true;
    }

    void Cursor::setNativeImageCursorEnabled(bool native_image_cursor_enabled)
    {
        if (m_native_image_cursor_enabled != native_image_cursor_enabled) {
            m_native_image_cursor_enabled = native_image_cursor_enabled;
            invalidateNativeCursorImage();
            refreshNativeCursor();
        }
    }

    bool Cursor::isNativeImageCursorEnabled() const
    {
        return m_native_image_cursor_enabled;
    }
} // namespace FIFE
