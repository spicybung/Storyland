#pragma once

#include "src/re/reVCS/render/PS2CloudShader.h"
#include <cstdint>

#ifdef _WIN32
#define STORYLAND_PS2_CLOUD_API APIENTRY
#else
#define STORYLAND_PS2_CLOUD_API
#endif

struct StorylandPs2CloudGlFunctions {
    using CreateShader = GLuint (STORYLAND_PS2_CLOUD_API*)(GLenum);
    using ShaderSource = void (STORYLAND_PS2_CLOUD_API*)(GLuint, GLsizei, const char* const*, const GLint*);
    using CompileShader = void (STORYLAND_PS2_CLOUD_API*)(GLuint);
    using GetShader = void (STORYLAND_PS2_CLOUD_API*)(GLuint, GLenum, GLint*);
    using DeleteShader = void (STORYLAND_PS2_CLOUD_API*)(GLuint);
    using CreateProgram = GLuint (STORYLAND_PS2_CLOUD_API*)();
    using AttachShader = void (STORYLAND_PS2_CLOUD_API*)(GLuint, GLuint);
    using LinkProgram = void (STORYLAND_PS2_CLOUD_API*)(GLuint);
    using GetProgram = void (STORYLAND_PS2_CLOUD_API*)(GLuint, GLenum, GLint*);
    using DeleteProgram = void (STORYLAND_PS2_CLOUD_API*)(GLuint);
    using UseProgram = void (STORYLAND_PS2_CLOUD_API*)(GLuint);
    using GetUniform = GLint (STORYLAND_PS2_CLOUD_API*)(GLuint, const char*);
    using UniformInteger = void (STORYLAND_PS2_CLOUD_API*)(GLint, GLint);

    CreateShader createShader = nullptr;
    ShaderSource shaderSource = nullptr;
    CompileShader compileShader = nullptr;
    GetShader getShader = nullptr;
    DeleteShader deleteShader = nullptr;
    CreateProgram createProgram = nullptr;
    AttachShader attachShader = nullptr;
    LinkProgram linkProgram = nullptr;
    GetProgram getProgram = nullptr;
    DeleteProgram deleteProgram = nullptr;
    UseProgram useProgram = nullptr;
    GetUniform getUniform = nullptr;
    UniformInteger uniformInteger = nullptr;

    bool valid() const {
        return createShader && shaderSource && compileShader && getShader && deleteShader &&
            createProgram && attachShader && linkProgram && getProgram && deleteProgram &&
            useProgram && getUniform && uniformInteger;
    }
};

inline StorylandPs2CloudGlFunctions storylandPs2CloudGlFunctions() {
    StorylandPs2CloudGlFunctions functions;
#ifdef _WIN32
    const auto address = [](const char* name) {
        const PROC result = wglGetProcAddress(name);
        const auto value = reinterpret_cast<uintptr_t>(result);
        return value > 3 && value != uintptr_t(-1) ? result : nullptr;
    };
    functions.createShader = reinterpret_cast<StorylandPs2CloudGlFunctions::CreateShader>(address("glCreateShader"));
    functions.shaderSource = reinterpret_cast<StorylandPs2CloudGlFunctions::ShaderSource>(address("glShaderSource"));
    functions.compileShader = reinterpret_cast<StorylandPs2CloudGlFunctions::CompileShader>(address("glCompileShader"));
    functions.getShader = reinterpret_cast<StorylandPs2CloudGlFunctions::GetShader>(address("glGetShaderiv"));
    functions.deleteShader = reinterpret_cast<StorylandPs2CloudGlFunctions::DeleteShader>(address("glDeleteShader"));
    functions.createProgram = reinterpret_cast<StorylandPs2CloudGlFunctions::CreateProgram>(address("glCreateProgram"));
    functions.attachShader = reinterpret_cast<StorylandPs2CloudGlFunctions::AttachShader>(address("glAttachShader"));
    functions.linkProgram = reinterpret_cast<StorylandPs2CloudGlFunctions::LinkProgram>(address("glLinkProgram"));
    functions.getProgram = reinterpret_cast<StorylandPs2CloudGlFunctions::GetProgram>(address("glGetProgramiv"));
    functions.deleteProgram = reinterpret_cast<StorylandPs2CloudGlFunctions::DeleteProgram>(address("glDeleteProgram"));
    functions.useProgram = reinterpret_cast<StorylandPs2CloudGlFunctions::UseProgram>(address("glUseProgram"));
    functions.getUniform = reinterpret_cast<StorylandPs2CloudGlFunctions::GetUniform>(address("glGetUniformLocation"));
    functions.uniformInteger = reinterpret_cast<StorylandPs2CloudGlFunctions::UniformInteger>(address("glUniform1i"));
#else
    functions.createShader = glCreateShader;
    functions.shaderSource = glShaderSource;
    functions.compileShader = glCompileShader;
    functions.getShader = glGetShaderiv;
    functions.deleteShader = glDeleteShader;
    functions.createProgram = glCreateProgram;
    functions.attachShader = glAttachShader;
    functions.linkProgram = glLinkProgram;
    functions.getProgram = glGetProgramiv;
    functions.deleteProgram = glDeleteProgram;
    functions.useProgram = glUseProgram;
    functions.getUniform = glGetUniformLocation;
    functions.uniformInteger = glUniform1i;
#endif
    return functions;
}

inline GLuint storylandPs2CompileCloudShader(const StorylandPs2CloudGlFunctions& functions,
    GLenum type, const char* source) {
#ifdef __ANDROID__
    const std::string translated = storylandAndroidShader(source, type == GL_VERTEX_SHADER);
    source = translated.c_str();
#endif
    const GLuint shader = functions.createShader(type);
    if (!shader) return 0;
    functions.shaderSource(shader, 1, &source, nullptr);
    functions.compileShader(shader);
    GLint compiled = 0;
    functions.getShader(shader, 0x8B81, &compiled);
    if (!compiled) {
        functions.deleteShader(shader);
        return 0;
    }
    return shader;
}

inline bool storylandPs2BeginCloudProgram(uint32_t& resource, int& previousProgram) {
    const auto functions = storylandPs2CloudGlFunctions();
    if (!functions.valid()) return false;
    if (!resource) {
        const GLuint vertex = storylandPs2CompileCloudShader(functions, 0x8B31,
            StorylandVcsPs2CloudVertexShader);
        const GLuint fragment = storylandPs2CompileCloudShader(functions, 0x8B30,
            StorylandVcsPs2CloudFragmentShader);
        if (!vertex || !fragment) {
            if (vertex) functions.deleteShader(vertex);
            if (fragment) functions.deleteShader(fragment);
            return false;
        }
        const GLuint program = functions.createProgram();
        if (!program) {
            functions.deleteShader(vertex);
            functions.deleteShader(fragment);
            return false;
        }
        functions.attachShader(program, vertex);
        functions.attachShader(program, fragment);
        functions.linkProgram(program);
        functions.deleteShader(vertex);
        functions.deleteShader(fragment);
        GLint linked = 0;
        functions.getProgram(program, 0x8B82, &linked);
        if (!linked) {
            functions.deleteProgram(program);
            return false;
        }
        resource = program;
    }
    glGetIntegerv(0x8B8D, &previousProgram);
    functions.useProgram(resource);
    functions.uniformInteger(functions.getUniform(resource, "tex0"), 0);
    return true;
}

inline void storylandPs2EndCloudProgram(int previousProgram) {
    const auto functions = storylandPs2CloudGlFunctions();
    if (functions.useProgram) functions.useProgram(GLuint(previousProgram));
}

inline void storylandPs2ReleaseCloudProgram(uint32_t& resource) {
    if (!resource) return;
    const auto functions = storylandPs2CloudGlFunctions();
    if (functions.deleteProgram) functions.deleteProgram(resource);
    resource = 0;
}

#undef STORYLAND_PS2_CLOUD_API
