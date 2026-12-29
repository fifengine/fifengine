// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#include "shaderloader.h"

#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "video/glcore/glad/glcore_glad.h"
#include "video/glcore/shader_compat.glsl.h"

namespace FIFE
{
    namespace
    {
        constexpr char const * spriteVS = R"(
GLCORE_ATTRIBUTE vec3 aPosition;
GLCORE_ATTRIBUTE vec2 aTexCoord;
GLCORE_ATTRIBUTE vec4 aColor;
GLCORE_ATTRIBUTE vec2 aDepthTexCoord;
GLCORE_ATTRIBUTE vec3 aDepthInfo;
GLCORE_VARYING_OUT vec2 vTexCoord;
GLCORE_VARYING_OUT vec4 vColor;
GLCORE_VARYING_OUT float vAnchorDepth;
GLCORE_VARYING_OUT vec2 vDepthTexCoord;
GLCORE_VARYING_OUT vec3 vDepthInfo;
uniform mat4 uProjection;
void main() {
    gl_Position = uProjection * vec4(aPosition.xy, 0.0, 1.0);
    vTexCoord = aTexCoord;
    vColor = aColor;
    vAnchorDepth = aPosition.z;
    vDepthTexCoord = aDepthTexCoord;
    vDepthInfo = aDepthInfo;
}
)";

        // aPosition.z carries the negated sort anchor so view-space depth d
        // increases away from the viewer, matching computeDepthFromAnchor() and
        // GL window depth. Higher sort anchors therefore stay nearer.
        constexpr char const * depthFSCommon = R"(
GLCORE_VARYING_IN float vAnchorDepth;
GLCORE_VARYING_IN vec2 vDepthTexCoord;
GLCORE_VARYING_IN vec3 vDepthInfo;
uniform sampler2D uDepthAtlas;
uniform int uHasDepthMap;
uniform vec2 uDepthWindow;
uniform float uDepthMode;
uniform float uDepthAlphaCutoff;
uniform float uDepthPass;
#ifdef FIFE_HAS_FRAG_DEPTH
float fifeResolveDepth(float anchorDepth, vec3 depthInfo, vec2 depthUv) {
    float d = anchorDepth;
    if (uHasDepthMap != 0 && depthInfo.z > 0.5) {
        float t = GLCORE_TEXTURE(uDepthAtlas, depthUv).r;
        d += mix(depthInfo.x, depthInfo.y, clamp(t, 0.0, 1.0));
    }
    float span = uDepthWindow.y - uDepthWindow.x;
    return span != 0.0 ? clamp((d - uDepthWindow.x) / span, 0.0, 1.0) : 0.5;
}
#endif
)";

        constexpr char const * depthFSWrite = R"(
    if (uDepthPass > 0.5 && vDepthInfo.z > 0.5 && FIFE_DEPTH_COLOR.a < uDepthAlphaCutoff) discard;
#ifdef FIFE_HAS_FRAG_DEPTH
    if (uDepthMode > 0.5) {
        GLCORE_FRAGDEPTH = fifeResolveDepth(vAnchorDepth, vDepthInfo, vDepthTexCoord);
    }
#endif
)";

        constexpr char const * spriteFSPrefix = R"(
#define FIFE_DEPTH_COLOR c
GLCORE_VARYING_IN vec2 vTexCoord;
GLCORE_VARYING_IN vec4 vColor;
uniform sampler2D uTexture0;
uniform vec4 uColor;
uniform float uAlphaTest;
)";
        constexpr char const * spriteFSMain   = R"(
void main() {
    vec4 c = GLCORE_TEXTURE(uTexture0, vTexCoord) * vColor * uColor;
    if (c.a < uAlphaTest) discard;
)";
        constexpr char const * spriteFSSuffix = R"(
    GLCORE_FRAGCOLOR = c;
}
)";

        std::string const & spriteFsSource()
        {
            static std::string const source =
                std::string(spriteFSPrefix) + depthFSCommon + spriteFSMain + depthFSWrite + spriteFSSuffix;
            return source;
        }

        constexpr char const * primitiveVS = R"(
GLCORE_ATTRIBUTE vec2 aPosition;
GLCORE_ATTRIBUTE vec4 aColor;
GLCORE_VARYING_OUT vec4 vColor;
uniform mat4 uProjection;
void main() {
    gl_Position = uProjection * vec4(aPosition, 0.0, 1.0);
    vColor = aColor;
}
)";

        constexpr char const * primitiveFS = R"(
GLCORE_VARYING_IN vec4 vColor;
uniform vec4 uColor;
void main() {
    GLCORE_FRAGCOLOR = vColor * uColor;
}
)";

        constexpr char const * overlayFSPrefix = R"(
#define FIFE_DEPTH_COLOR result
GLCORE_VARYING_IN vec2 vTexCoord;
GLCORE_VARYING_IN vec4 vColor;
uniform sampler2D uTexture0;
uniform sampler2D uTexture1;
uniform vec4 uFactor;
uniform int uOverlayMode;
uniform vec4 uColor;
uniform float uAlphaTest;
)";
        constexpr char const * overlayFSMain   = R"(
void main() {
    vec4 base = GLCORE_TEXTURE(uTexture0, vTexCoord) * vColor;
    vec4 result = base;
    if (uOverlayMode == 1) {
        vec4 overlay = GLCORE_TEXTURE(uTexture1, vTexCoord);
        result.rgb = mix(base.rgb, uFactor.rgb, overlay.a * uFactor.a);
    } else if (uOverlayMode == 2) {
        vec4 overlay = GLCORE_TEXTURE(uTexture1, vTexCoord);
        result.rgb = mix(base.rgb, overlay.rgb, uFactor.a);
    } else if (uOverlayMode == 3) {
        vec4 overlay = GLCORE_TEXTURE(uTexture1, vTexCoord);
        result.rgb = base.rgb * overlay.rgb;
    }
    result *= uColor;
    if (result.a < uAlphaTest) discard;
)";
        constexpr char const * overlayFSSuffix = R"(
    GLCORE_FRAGCOLOR = result;
}
)";

        std::string const & overlayFsSource()
        {
            static std::string const source =
                std::string(overlayFSPrefix) + depthFSCommon + overlayFSMain + depthFSWrite + overlayFSSuffix;
            return source;
        }

        constexpr char const * lightFS = R"(
uniform vec4 uColor;
uniform float uIntensity;
void main() {
    GLCORE_FRAGCOLOR = vec4(uColor.rgb * uIntensity, uColor.a);
}
)";

        constexpr char const * particleSpriteVS = R"(
GLCORE_ATTRIBUTE vec2 aCorner;
GLCORE_ATTRIBUTE vec2 aInstancePos;
GLCORE_ATTRIBUTE vec2 aInstanceSize;
GLCORE_ATTRIBUTE vec4 aInstanceUv;
GLCORE_ATTRIBUTE vec4 aInstanceColor;
GLCORE_VARYING_OUT vec2 vUv;
GLCORE_VARYING_OUT vec4 vColor;
uniform mat4 uProjection;
void main() {
    vUv = mix(aInstanceUv.xy, aInstanceUv.zw, aCorner);
    vColor = aInstanceColor;
    gl_Position = uProjection * vec4(aInstancePos + aCorner * aInstanceSize, 0.0, 1.0);
}
)";

        constexpr char const * particleSpriteFS = R"(
GLCORE_VARYING_IN vec2 vUv;
GLCORE_VARYING_IN vec4 vColor;
uniform sampler2D uTexture0;
uniform float uAlphaTest;
void main() {
    vec4 c = GLCORE_TEXTURE(uTexture0, vUv) * vColor;
    if (c.a < uAlphaTest) discard;
    GLCORE_FRAGCOLOR = c;
}
)";

        struct ProgramSource
        {
                char const * vs;
                char const * fs;
        };

        ProgramSource sourceFor(GLCoreProgram program)
        {
            switch (program) {
            case GLCoreProgram::Sprite:
                return {.vs = spriteVS, .fs = spriteFsSource().c_str()};
            case GLCoreProgram::Primitive:
                return {.vs = primitiveVS, .fs = primitiveFS};
            case GLCoreProgram::Overlay:
                return {.vs = spriteVS, .fs = overlayFsSource().c_str()};
            case GLCoreProgram::Light:
                return {.vs = primitiveVS, .fs = lightFS};
            }
            return {.vs = spriteVS, .fs = spriteFsSource().c_str()};
        }

        ProgramSource builtinSourceFor(BuiltinProgram program)
        {
            switch (program) {
            case BuiltinProgram::Sprite:
                return sourceFor(GLCoreProgram::Sprite);
            case BuiltinProgram::Primitive:
                return sourceFor(GLCoreProgram::Primitive);
            case BuiltinProgram::Overlay:
                return sourceFor(GLCoreProgram::Overlay);
            case BuiltinProgram::Light:
                return sourceFor(GLCoreProgram::Light);
            case BuiltinProgram::ParticleSprite:
                return {.vs = particleSpriteVS, .fs = particleSpriteFS};
            }
            return {.vs = nullptr, .fs = nullptr};
        }
    } // namespace

    ShaderDialect dialectFor(GLProfile profile)
    {
        switch (profile) {
        case GLProfile::Core33:
            return ShaderDialect::GLSL_330;
        case GLProfile::ES2:
            return ShaderDialect::ESSL_100;
        case GLProfile::Core43:
            return ShaderDialect::GLSL_430;
        case GLProfile::ES31:
            return ShaderDialect::ESSL_310;
        }
        return ShaderDialect::GLSL_330;
    }

    std::string const & preambleFor(ShaderDialect dialect, bool hasFragDepthExt)
    {
        // Keep the Tier A GLCORE_* aliases so the existing four program sources
        // compile unchanged in every dialect.
        constexpr char const * legacyGlsl      = R"(
#define GLCORE_ATTRIBUTE in
#define GLCORE_VARYING_OUT out
#define GLCORE_VARYING_IN in
#define GLCORE_TEXTURE texture
out vec4 glcore_FragColor;
#define GLCORE_FRAGCOLOR glcore_FragColor
)";
        constexpr char const * nativeFragDepth = "#define FIFE_HAS_FRAG_DEPTH\n#define GLCORE_FRAGDEPTH gl_FragDepth\n";
        constexpr char const * extFragDepth =
            "#extension GL_EXT_frag_depth : enable\n"
            "#define FIFE_HAS_FRAG_DEPTH\n"
            "#define GLCORE_FRAGDEPTH gl_FragDepthEXT\n";
        constexpr char const * essl100Tail = R"(precision mediump float;
precision mediump int;
#define FIFE_VERTEX_IN attribute
#define FIFE_VERTEX_OUT varying
#define FIFE_FRAG_IN varying
#define FIFE_FRAG_OUT_DECL
#define FIFE_FRAG_COLOR gl_FragColor
#define FIFE_TEXTURE texture2D
#define GLCORE_ATTRIBUTE attribute
#define GLCORE_VARYING_OUT varying
#define GLCORE_VARYING_IN varying
#define GLCORE_TEXTURE texture2D
#define GLCORE_FRAGCOLOR gl_FragColor
)";
        static std::string const glsl330 =
            std::string("#version 330 core\n") + nativeFragDepth + kShaderCompatMacros + legacyGlsl;
        static std::string const glsl430 =
            std::string("#version 430 core\n") + nativeFragDepth + kShaderCompatMacros + legacyGlsl;
        static std::string const essl100          = std::string("#version 100\n") + essl100Tail;
        static std::string const essl100FragDepth = std::string("#version 100\n") + extFragDepth + essl100Tail;
        static std::string const essl310          = std::string("#version 310 es\n") + nativeFragDepth +
                                                    R"(precision highp float;
precision highp int;
#define FIFE_VERTEX_IN in
#define FIFE_VERTEX_OUT out
#define FIFE_FRAG_IN in
#define FIFE_FRAG_OUT_DECL out vec4 fife_fragColor;
#define FIFE_FRAG_COLOR fife_fragColor
#define FIFE_TEXTURE texture
#define GLCORE_ATTRIBUTE in
#define GLCORE_VARYING_OUT out
#define GLCORE_VARYING_IN in
#define GLCORE_TEXTURE texture
out vec4 glcore_FragColor;
#define GLCORE_FRAGCOLOR glcore_FragColor
)";

        switch (dialect) {
        case ShaderDialect::GLSL_330:
            return glsl330;
        case ShaderDialect::GLSL_430:
            return glsl430;
        case ShaderDialect::ESSL_100:
            return hasFragDepthExt ? essl100FragDepth : essl100;
        case ShaderDialect::ESSL_310:
            return essl310;
        }
        return glsl330;
    }

    bool supportsProgram(ShaderDialect /*dialect*/, BuiltinProgram /*program*/)
    {
        return true;
    }

    char const * builtinSource(BuiltinProgram program, bool vertex)
    {
        ProgramSource const source = builtinSourceFor(program);
        return vertex ? source.vs : source.fs;
    }

    std::unique_ptr<GLCoreShader> createBuiltin(
        ShaderDialect dialect, BuiltinProgram program, std::string& error, bool hasFragDepthExt)
    {
        error.clear();
        ProgramSource const source = builtinSourceFor(program);
        if (source.vs == nullptr || source.fs == nullptr) {
            error = "Unsupported builtin program";
            return nullptr;
        }

        std::string const & preamble = preambleFor(dialect, hasFragDepthExt);
        std::string const vs         = preamble + source.vs;
        std::string const fs         = preamble + source.fs;

        std::vector<std::pair<uint32_t, char const *>> attributeBindings;
        if (program == BuiltinProgram::ParticleSprite) {
            attributeBindings = {
                {0, "aCorner"}, {1, "aInstancePos"}, {2, "aInstanceSize"}, {3, "aInstanceUv"}, {4, "aInstanceColor"}};
        } else {
            attributeBindings = {{3, "aDepthTexCoord"}, {4, "aDepthInfo"}};
        }

        auto shader = std::make_unique<GLCoreShader>(GLProfile::Core33, vs.c_str(), fs.c_str(), attributeBindings);
        if (!shader->isLinked()) {
            error = "Failed to link builtin program";
        }
        return shader;
    }

    bool compileBuiltin(ShaderDialect dialect, BuiltinProgram program, std::string& error, bool hasFragDepthExt)
    {
        auto shader = createBuiltin(dialect, program, error, hasFragDepthExt);
        return shader != nullptr && shader->isLinked();
    }

    char const * glcorePreamble(GLProfile profile)
    {
        static std::string const core = preambleFor(ShaderDialect::GLSL_330);
        static std::string const es   = preambleFor(ShaderDialect::ESSL_100);
        return profile == GLProfile::Core33 ? core.c_str() : es.c_str();
    }

    ShaderLoader::ShaderLoader(GLProfile profile, bool hasFragDepthExt)
    {
        char const * const preamble = preambleFor(dialectFor(profile), hasFragDepthExt).c_str();
        std::vector<std::pair<uint32_t, char const *>> const depthAttributes = {
            {3, "aDepthTexCoord"}, {4, "aDepthInfo"}};
        for (size_t i = 0U; i < m_programs.size(); ++i) {
            ProgramSource const source = sourceFor(static_cast<GLCoreProgram>(i));
            std::string const vs       = std::string(preamble) + source.vs;
            std::string const fs       = std::string(preamble) + source.fs;
            m_programs.at(i) = std::make_unique<GLCoreShader>(profile, vs.c_str(), fs.c_str(), depthAttributes);
        }
    }

    ShaderLoader::~ShaderLoader() = default;

    GLCoreShader const & ShaderLoader::get(GLCoreProgram program) const
    {
        auto const & shader = m_programs.at(static_cast<size_t>(program));
        if (!shader) {
            throw std::runtime_error("GLCore shader program is null");
        }
        return *shader;
    }

    int32_t ShaderLoader::uniform(GLCoreProgram program, char const * name) const
    {
        return get(program).uniform(name);
    }
} // namespace FIFE
