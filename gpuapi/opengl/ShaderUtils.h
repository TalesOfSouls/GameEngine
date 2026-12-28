/**
 * Shader helpers for the GPU API
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_OPENGL_SHADER_UTILS_H
#define COMS_GPUAPI_OPENGL_SHADER_UTILS_H

#include "../../stdlib/Stdlib.h"
#include "../../asset/AssetArchive.cpp"
#include "../../log/Log.h"
#include "../../log/Stats.h"
#include "../../log/PerformanceProfiler.h"
#include "../../object/Vertex.h"
#include "../../utils/StringUtils.h"
#include "Pipeline.h"
#include "Opengl.h"
#include "PipelineCache.h"
#include "../ShaderType.h"
#include "../GpuAttributeType.h"
#include "../ShaderOptimize.h"

struct OpenglVertexInputAttributeDescription {
    uint32 location;
    uint32 count;

    // Data type in the buffer (e.g. GL_FLOAT, GL_INT, GL_UNSIGNED_BYTE)
    int32 format;
    int32 stride;
    int32 offset;

    // false = the shader receives floats (integer formats are converted, e.g. 1 -> 1.0)
    // true = the shader receives the integer bits unchanged (glVertexAttribIFormat, `in int`/`in uint`)
    // WARNING: Integer attributes are broken on some drivers (e.g. Intel UHD 620, 27.20.100.8681).
    //          They were converted to floats there, which turned sampler 1 into 0x3F800000.
    //          Prefer float conversion/normalized bytes which work everywhere.
    bool integer;

    // Only for integer formats with integer = false: map to [0, 1] (unsigned) or [-1, 1] (signed)
    bool normalized;
};

CONSTEXPR inline
int32 gpuapi_shader_type_index(ShaderType type) NO_EXCEPT
{
    switch (type) {
        case SHADER_TYPE_VERTEX:
            return GL_VERTEX_SHADER;
        case SHADER_TYPE_FRAGMENT:
            return GL_FRAGMENT_SHADER;
        default:
            UNREACHABLE();
    }
}

// Set value based on uniform location for the currently bound program
FORCE_INLINE
void gpuapi_uniform_buffer_update(uint32 location, bool value) NO_EXCEPT
{
    glUniform1i(location, (int32) value);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(value));
}

FORCE_INLINE
void gpuapi_uniform_buffer_update(uint32 location, int32 value) NO_EXCEPT
{
    glUniform1i(location, value);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(value));
}

FORCE_INLINE
void gpuapi_uniform_buffer_update(uint32 location, const int32* value, int32 length) NO_EXCEPT
{
    glUniform1iv(location, length, value);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(*value) * length);
}

FORCE_INLINE
void gpuapi_uniform_buffer_update(uint32 location, uint32 value) NO_EXCEPT
{
    glUniform1ui(location, value);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(value));
}

FORCE_INLINE
void gpuapi_uniform_buffer_update(uint32 location, f32 value) NO_EXCEPT
{
    glUniform1f(location, value);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(value));
}

FORCE_INLINE
void gpuapi_uniform_buffer_update_v2(uint32 location, const f32* value) NO_EXCEPT
{
    glUniform2fv(location, 1, value);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(*value) * 2);
}

FORCE_INLINE
void gpuapi_uniform_buffer_update_v3(uint32 location, const f32* value) NO_EXCEPT
{
    glUniform3fv(location, 1, value);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(*value) * 3);
}

FORCE_INLINE
void gpuapi_uniform_buffer_update(uint32 location, v3_f32 value) NO_EXCEPT
{
    glUniform3fv(location, 1, value.vec);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(f32) * 3);
}

FORCE_INLINE
void gpuapi_uniform_buffer_update_v4(uint32 location, const f32* value) NO_EXCEPT
{
    glUniform4fv(location, 1, value);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(*value) * 4);
}

FORCE_INLINE
void gpuapi_uniform_buffer_update(uint32 location, v4_f32 value) NO_EXCEPT
{
    glUniform4fv(location, 1, value.vec);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(f32) * 4);
}

FORCE_INLINE
void gpuapi_uniform_buffer_update_m2(uint32 location, const f32* value) NO_EXCEPT
{
    glUniformMatrix2fv(location, 1, GL_FALSE, value);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(*value) * 4);
}

FORCE_INLINE
void gpuapi_uniform_buffer_update_m3(uint32 location, const f32* value) NO_EXCEPT
{
    glUniformMatrix3fv(location, 1, GL_FALSE, value);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(*value) * 9);
}

FORCE_INLINE
void gpuapi_uniform_buffer_update_m4(uint32 location, const f32* value) NO_EXCEPT
{
    glUniformMatrix4fv(location, 1, GL_FALSE, value);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(*value) * 16);
}

// Array of vec4
FORCE_INLINE
void gpuapi_uniform_buffer_update_v4(uint32 location, const f32* value, int32 count) NO_EXCEPT
{
    glUniform4fv(location, count, value);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(*value) * 4 * count);
}

FORCE_INLINE
void gpuapi_uniform_buffer_update_v2(uint32 location, f32 x, f32 y) NO_EXCEPT
{
    const f32 v[2] = { x, y };
    glUniform2fv(location, 1, v);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(f32) * 2);
}

FORCE_INLINE
void gpuapi_uniform_buffer_update_v3(uint32 location, f32 x, f32 y, f32 z) NO_EXCEPT
{
    glUniform3f(location, x, y, z);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(f32) * 3);
}

FORCE_INLINE
void gpuapi_uniform_buffer_update_v4(uint32 location, f32 x, f32 y, f32 z, f32 w) NO_EXCEPT
{
    const f32 v[4] = { x, y, z, w };
    glUniform4fv(location, 1, v);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(f32) * 4);
}

FORCE_INLINE
void gpuapi_uniform_buffer_update_iv3(uint32 location, int32 x, int32 y, int32 z) NO_EXCEPT
{
    glUniform3i(location, x, y, z);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(int32) * 3);
}

FORCE_INLINE
void gpuapi_uniform_buffer_update_iv4(uint32 location, int32 x, int32 y, int32 z, int32 w) NO_EXCEPT
{
    glUniform4i(location, x, y, z, w);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(int32) * 4);
}

FORCE_INLINE
void gpuapi_uniform_buffer_update_uv4(uint32 location, uint32 x, uint32 y, uint32 z, uint32 w) NO_EXCEPT
{
    glUniform4ui(location, x, y, z, w);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(uint32) * 4);
}

// These versions are the DSA versions that don't require a program to be bound
FORCE_INLINE
void gpuapi_uniform_buffer_update(uint32 program, uint32 location, bool value) NO_EXCEPT
{
    glProgramUniform1i(program, location, (int32) value);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(value));
}

FORCE_INLINE
void gpuapi_uniform_buffer_update(uint32 program, uint32 location, int32 value) NO_EXCEPT
{
    glProgramUniform1i(program, location, value);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(value));
}

FORCE_INLINE
void gpuapi_uniform_buffer_update(uint32 program, uint32 location, const int32* value, int32 length) NO_EXCEPT
{
    glProgramUniform1iv(program, location, length, value);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(*value) * length);
}

FORCE_INLINE
void gpuapi_uniform_buffer_update(uint32 program, uint32 location, uint32 value) NO_EXCEPT
{
    glProgramUniform1ui(program, location, value);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(value));
}

FORCE_INLINE
void gpuapi_uniform_buffer_update(uint32 program, uint32 location, f32 value) NO_EXCEPT
{
    glProgramUniform1f(program, location, value);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(value));
}

FORCE_INLINE
void gpuapi_uniform_buffer_update_v2(uint32 program, uint32 location, const f32* value) NO_EXCEPT
{
    glProgramUniform2fv(program, location, 1, value);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(*value) * 2);
}

FORCE_INLINE
void gpuapi_uniform_buffer_update_v3(uint32 program, uint32 location, const f32* value) NO_EXCEPT
{
    glProgramUniform3fv(program, location, 1, value);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(*value) * 3);
}

FORCE_INLINE
void gpuapi_uniform_buffer_update(uint32 program, uint32 location, v3_f32 value) NO_EXCEPT
{
    glProgramUniform3fv(program, location, 1, value.vec);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(f32) * 3);
}

FORCE_INLINE
void gpuapi_uniform_buffer_update_v4(uint32 program, uint32 location, const f32* value) NO_EXCEPT
{
    glProgramUniform4fv(program, location, 1, value);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(*value) * 4);
}

FORCE_INLINE
void gpuapi_uniform_buffer_update(uint32 program, uint32 location, v4_f32 value) NO_EXCEPT
{
    glProgramUniform4fv(program, location, 1, value.vec);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(f32) * 4);
}

FORCE_INLINE
void gpuapi_uniform_buffer_update_m2(uint32 program, uint32 location, const f32* value) NO_EXCEPT
{
    glProgramUniformMatrix2fv(program, location, 1, GL_FALSE, value);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(*value) * 4);
}

FORCE_INLINE
void gpuapi_uniform_buffer_update_m3(uint32 program, uint32 location, const f32* value) NO_EXCEPT
{
    glProgramUniformMatrix3fv(program, location, 1, GL_FALSE, value);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(*value) * 9);
}

FORCE_INLINE
void gpuapi_uniform_buffer_update_m4(uint32 program, uint32 location, const f32* value) NO_EXCEPT
{
    glProgramUniformMatrix4fv(program, location, 1, GL_FALSE, value);
    STATS_INCREMENT_BY(DEBUG_COUNTER_GPU_UPLOAD, sizeof(*value) * 16);
}

FORCE_INLINE
uint32 opengl_get_attrib_location(uint32 id, const char* name) NO_EXCEPT
{
    // By using this you can retrieve the shader variable name at a point where and when you know it
    // BUT set values later on in generalized functions without knowing the shader variable name
    // Basically like pointers
    return glGetAttribLocation(id, name);
}

FORCE_INLINE
void opengl_check_link_errors(uint32 id, char* log) NO_EXCEPT
{
    GLint success;
    glGetProgramiv(id, GL_LINK_STATUS, &success);
    if (!success) {
        glGetProgramInfoLog(id, 1024, NULL, log);
    }
}

FORCE_INLINE
void opengl_check_compile_errors(uint32 id, char* log) NO_EXCEPT
{
    GLint success;
    glGetShaderiv(id, GL_COMPILE_STATUS, &success);
    if (!success) {
        glGetShaderInfoLog(id, 1024, NULL, log);
    }
}

CONSTEXPR FORCE_INLINE
int32 opengl_program_optimize(const char* __restrict input, char* __restrict output) NO_EXCEPT
{
    return shader_program_optimize(input, output);
}

/**
 * Compiles a shader stage
 *
 * @param GLenum      type    Shader stage
 * @param const char* source  Shader source
 * @param bool        fatal   false = a compile error is not an assert (e.g. hot reload), 0 is returned instead
 * @param const char* defines Optional source inserted after the #version line (e.g. "#define X\n"), NULL = none
 *                            Variants of one shader file without copies of it
 *
 * @return GLuint Shader, 0 on failure if !fatal
 */
GLuint gpuapi_shader_make(GLenum type, const char* __restrict source, bool fatal = true, const char* __restrict defines = NULL) NO_EXCEPT
{
    LOG_1("[INFO] Create shader %s", source);
    const GLuint shader = glCreateShader(type);

    if (defines && defines[0]) {
        // #version must stay the first line: version line | defines | #line (the error messages keep the line numbers) | rest
        const char* rest = source;
        while (*rest && *rest != '\n') {
            ++rest;
        }

        if (*rest == '\n') {
            ++rest;
        }

        GLchar* parts[4] = { (GLchar *) source, (GLchar *) defines, (GLchar *) "\n#line 2\n", (GLchar *) rest };
        GLint lengths[4] = { (GLint) (rest - source), -1, -1, -1 };
        glShaderSource(shader, 4, parts, lengths);
    } else {
        glShaderSource(shader, 1, (GLchar **) &source, NULL);
    }

    glCompileShader(shader);

    GLint status;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &status);

    #if (defined(DEBUG) && DEBUG) || (defined(INTERNAL) && INTERNAL)
        if (status == GL_FALSE) {
            GLint length;
            glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);

            GLchar info[4096];
            length = oms_min(length, (GLint) (ARRAY_COUNT(info) - 1));
            info[length] = '\0';
            glGetShaderInfoLog(shader, length, NULL, info);
            LOG_1(simple_string_init((char *) info, length));

            if (fatal) {
                ASSERT_THROW();
            }
        }
    #endif

    if (!fatal && status == GL_FALSE) {
        LOG_1("[ERROR] Failed shader creation %d %s", (int32) shader, source);
        glDeleteShader(shader);

        return 0;
    }

    LOG_1("[INFO] Created shader %d %s", (int32) shader, source);

    return shader;
}

// @todo Instead of passing the shaders one by one, pass one array called ShaderStage* shader_stages
// This way we can handle this more dynamic
//
// fatal = false: a link error is not an assert (e.g. hot reload), 0 is returned instead
//      vertex_shader/fragment_shader = 0 (failed compile) also returns 0
//      the shaders are deleted in every case
GLuint gpuapi_pipeline_make(
    GLuint vertex_shader,
    GLuint fragment_shader,
    GLint geometry_shader,
    bool fatal = true
) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_PIPELINE_MAKE, (char *) NULL, PROFILE_FLAG_SHOULD_LOG);

    if (!fatal && (!vertex_shader || !fragment_shader || geometry_shader == 0)) {
        if (geometry_shader > 0) {
            glDeleteShader(geometry_shader);
        }

        if (vertex_shader) {
            glDeleteShader(vertex_shader);
        }

        if (fragment_shader) {
            glDeleteShader(fragment_shader);
        }

        return 0;
    }

    LOG_1(
        "[INFO] Create pipeline %d - %d",
        (int32) vertex_shader, (int32) fragment_shader
    );
    GLuint program = glCreateProgram();

    if (geometry_shader > -1) {
        glAttachShader(program, geometry_shader);
    }

    glAttachShader(program, vertex_shader);
    glAttachShader(program, fragment_shader);
    glProgramParameteri(program, GL_PROGRAM_BINARY_RETRIEVABLE_HINT, GL_TRUE);
    glLinkProgram(program);

    GLint status;
    glGetProgramiv(program, GL_LINK_STATUS, &status);

    #if (defined(DEBUG) && DEBUG) || (defined(INTERNAL) && INTERNAL)
        if (status == GL_FALSE) {
            GLint length;
            glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length);

            GLchar info[4096];
            length = oms_min(length, (GLint) (ARRAY_COUNT(info) - 1));
            info[length] = '\0';
            glGetProgramInfoLog(program, length, NULL, info);
            LOG_1(simple_string_init((char *) info, length));

            if (fatal) {
                ASSERT_THROW();
            }
        }
    #endif

    if (geometry_shader > -1) {
        glDetachShader(program, geometry_shader);
    }

    glDetachShader(program, vertex_shader);
    glDetachShader(program, fragment_shader);

    if (geometry_shader > -1) {
        glDeleteShader(geometry_shader);
    }

    glDeleteShader(vertex_shader);
    glDeleteShader(fragment_shader);

    if (!fatal && status == GL_FALSE) {
        glDeleteProgram(program);

        return 0;
    }

    LOG_1(
        "[INFO] Created pipeline %d - %d",
        (int32) vertex_shader, (int32) fragment_shader
    );

    return program;
}

/**
 * Creates a compute pipeline (deletes the shader)
 *
 * @param GLuint    shader  Compute shader, 0 = failed compile
 * @param bool      fatal   false = a link error is not an assert (e.g. hot reload)
 *
 * @return GLuint Program, 0 on failure
 */
inline
GLuint gpuapi_pipeline_compute_make(GLuint shader, MAYBE_UNUSED bool fatal = true) NO_EXCEPT
{
    if (!shader) {
        return 0;
    }

    const GLuint program = glCreateProgram();
    glAttachShader(program, shader);
    glProgramParameteri(program, GL_PROGRAM_BINARY_RETRIEVABLE_HINT, GL_TRUE);
    glLinkProgram(program);

    GLint status;
    glGetProgramiv(program, GL_LINK_STATUS, &status);

    glDetachShader(program, shader);
    glDeleteShader(shader);

    if (status == GL_FALSE) {
        #if (defined(DEBUG) && DEBUG) || (defined(INTERNAL) && INTERNAL)
            GLint length;
            glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length);

            GLchar info[4096];
            length = oms_min(length, (GLint) (ARRAY_COUNT(info) - 1));
            info[length] = '\0';
            glGetProgramInfoLog(program, length, NULL, info);
            LOG_1(simple_string_init((char *) info, length));

            if (fatal) {
                ASSERT_THROW();
            }
        #endif

        glDeleteProgram(program);

        return 0;
    }

    return program;
}

FORCE_INLINE
void gpuapi_pipeline_use(uint32 id) NO_EXCEPT
{
    glUseProgram(id);
}

// Deletes the program and resets the id (0 is allowed, OpenGL ignores it)
FORCE_INLINE
void gpuapi_pipeline_delete(Pipeline* const pipeline) NO_EXCEPT
{
    glDeleteProgram(pipeline->id);
    pipeline->id = 0;
}

// Used for multi-buffering
inline
void gpuapi_attribute_setup_legacy(
    GpuAttributeType type,
    const OpenglVertexInputAttributeDescription* const attr
) NO_EXCEPT
{
    const int32 length = _GPUAPI_ATTRIBUTE_COUNT[type];
    const GLuint binding_index = 0;

    for (int32 i = 0; i < length; ++i) {
        glEnableVertexAttribArray(attr[i].location);

        if (attr[i].integer) {
            glVertexAttribIFormat(
                attr[i].location,
                attr[i].count,
                attr[i].format,
                attr[i].offset
            );
        } else {
            glVertexAttribFormat(
                attr[i].location,
                attr[i].count,
                attr[i].format,
                attr[i].normalized,
                attr[i].offset
            );
        }

        glVertexAttribBinding(attr[i].location, binding_index);
    }
}

inline
void gpuapi_attribute_setup(
    uint32 vao, uint32 binding_index,
    GpuAttributeType type,
    const OpenglVertexInputAttributeDescription* const attr
) NO_EXCEPT
{
    const int32 length = _GPUAPI_ATTRIBUTE_COUNT[type];

    for (int32 i = 0; i < length; ++i) {
        const uint32 relative_offset = (uint32)attr[i].offset;

        if (attr[i].integer) {
            glVertexArrayAttribIFormat(
                vao,
                attr[i].location,
                attr[i].count,
                attr[i].format,
                relative_offset
            );
        } else {
            glVertexArrayAttribFormat(
                vao,
                attr[i].location,
                attr[i].count,
                attr[i].format,
                attr[i].normalized,
                relative_offset
            );
        }

        glVertexArrayAttribBinding(
            vao,
            attr[i].location,
            binding_index
        );

        glEnableVertexArrayAttrib(
            vao,
            attr[i].location
        );
    }
}

// used for relative static content
inline
void gpuapi_attribute_setup_static_legacy(
    GpuAttributeType type,
    const OpenglVertexInputAttributeDescription* const attr
) NO_EXCEPT
{
    const int32 length = _GPUAPI_ATTRIBUTE_COUNT[type];
    for (int32 i = 0; i < length; ++i) {
        uintptr_t offset = attr[i].offset;
        if (attr[i].integer) {
            glVertexAttribIPointer(
                attr[i].location,
                attr[i].count,
                attr[i].format,
                attr[i].stride,
                (void *) offset
            );
        } else {
            glVertexAttribPointer(
                attr[i].location,
                attr[i].count,
                attr[i].format,
                attr[i].normalized,
                attr[i].stride,
                (void *) offset
            );
        }
        glEnableVertexAttribArray(attr[i].location);
    }
}

inline
void gpuapi_attribute_setup_static(
    uint32 vao, uint32 binding_index,
    GpuAttributeType type, const OpenglVertexInputAttributeDescription* const attr
) NO_EXCEPT
{
    const int32 length = _GPUAPI_ATTRIBUTE_COUNT[type];
    for (int32 i = 0; i < length; ++i) {
        const uint32 relative_offset = (uint32) attr[i].offset;

        if (attr[i].integer) {
            glVertexArrayAttribIFormat(
                vao,
                attr[i].location,
                attr[i].count,
                attr[i].format,
                relative_offset
            );
        } else {
            glVertexArrayAttribFormat(
                vao,
                attr[i].location,
                attr[i].count,
                attr[i].format,
                attr[i].normalized,
                relative_offset
            );
        }

        glVertexArrayAttribBinding(vao, attr[i].location, binding_index);
        glEnableVertexArrayAttrib(vao, attr[i].location);
    }
}

/**
 * We simulate descriptors that exist for other GPU APIs like vulkan and DirectX
 */
FORCE_INLINE
void gpuapi_descriptor_set_layout_create(
    Pipeline* const __restrict pipeline,
    const OpenglDescriptorSetLayoutBinding* const __restrict bindings, int32 binding_length
) NO_EXCEPT
{
    for (int32 i = 0; i < binding_length; ++i) {
        pipeline->descriptor_set_layout[i].binding = glGetUniformLocation(pipeline->id, bindings[i].name);
        pipeline->descriptor_set_layout[i].name = bindings[i].name;
    }
}

// Checks if a character is a valid var name character
CONSTEXPR static inline bool gpuapi_is_var_name(char c) NO_EXCEPT
{
    return (c >= 'a' && c <= 'z')
        || (c >= 'A' && c <= 'Z')
        || (c >= '0' && c <= '9')
        || c == '_';
}

// Returns layout(location = N) of uniform name
static int32 gpuapi_uniform_location(const char* __restrict src, const char* __restrict name) NO_EXCEPT
{
    size_t name_len = str_length(name);

    for (const char* u = str_find(src, "uniform"); u; u = str_find(u + 7, "uniform")) {
        if ((u > src && gpuapi_is_var_name(u[-1])) || gpuapi_is_var_name(u[7])) {
            continue;
        }

        const char* end = str_find(u, ';');
        if (!end) {
            break;
        }

        bool found = false;
        for (const char* p = str_find(u + 7, name); p && p < end; p = str_find(p + 1, name)) {
            if (!gpuapi_is_var_name(p[-1])
                && !gpuapi_is_var_name(p[name_len])
            ) {
                found = true; break;
            }
        }

        if (!found) {
            continue;
        }

        // Walk back to the start of the statement and look for "location = N"
        const char* start = u;
        while (start > src && start[-1] != ';' && start[-1] != '}') {
            --start;
        }

        const char* loc = str_find(start, "location");
        if (!loc || loc > u) {
            return -1;
        }

        loc = str_find(loc, '=');

        return loc ? (int32) str_to_int(str_skip_empty(loc + 1)) : -1;
    }

    return -1;
}

/**
 * Instead of using GPU api functions to create the descriptor we parse the shader itself
 * This avoids one GPU interaction.
 * However, that means you need to have the shader as string in memory at this point.
 * If you don't want this you can use the version that uses the GPU api
 *
 * WARNING: If you use this your uniforms MUST have an explicit location e.g.
 *          layout (location = N) ...;
 */
//
// fatal = false: a missing uniform is not an assert (e.g. hot reload), false is returned instead
FORCE_INLINE
bool gpuapi_descriptor_set_layout_create(
    Pipeline* const __restrict pipeline,
    const OpenglDescriptorSetLayoutBinding* const __restrict bindings, int32 binding_length,
    const char* const* __restrict shader_sources, int32 shader_count,
    bool fatal = true
) NO_EXCEPT
{
    bool success = true;

    for (int32 i = 0; i < binding_length; ++i) {
        pipeline->descriptor_set_layout[i].name = bindings[i].name;
        pipeline->descriptor_set_layout[i].binding = -1;

        for (int32 s = 0; s < shader_count && pipeline->descriptor_set_layout[i].binding < 0; ++s) {
            pipeline->descriptor_set_layout[i].binding = gpuapi_uniform_location(
                shader_sources[s],
                bindings[i].name
            );
        }

        if (pipeline->descriptor_set_layout[i].binding < 0) {
            LOG_1("[ERROR] Uniform %s has no explicit location", bindings[i].name);
            success = false;
        }

        if (fatal) {
            ASSERT_TRUE(pipeline->descriptor_set_layout[i].binding >= 0);
        }
    }

    return success;
}

template <unsigned N>
struct OpenglVertexInputAttributeDescriptionArray
{
    OpenglVertexInputAttributeDescription data[N]{};
};

template<GpuAttributeType T>
CONSTEVAL
auto gpuapi_attribute_info_create() NO_EXCEPT
{
    OpenglVertexInputAttributeDescriptionArray<_GPUAPI_ATTRIBUTE_COUNT[T]> attr = {};

    switch (T) {
        case GPU_ATTRIBUTE_TYPE_VERTEX_3D: {
            attr.data[0] = {
                SMN(location) 0,
                SMN(count) 3,
                SMN(format) GL_FLOAT,
                SMN(stride) sizeof(Vertex3D),
                SMN(offset) (int32) offsetof(Vertex3D, position)
            };

            attr.data[1] = {
                SMN(location) 1,
                SMN(count) 3,
                SMN(format) GL_FLOAT,
                SMN(stride) sizeof(Vertex3D),
                SMN(offset) (int32) offsetof(Vertex3D, normal)
            };

            attr.data[2] = {
                SMN(location) 2,
                SMN(count) 2,
                SMN(format) GL_FLOAT,
                SMN(stride) sizeof(Vertex3D),
                SMN(offset) (int32) offsetof(Vertex3D, tex_coord)
            };

            attr.data[3] = {
                SMN(location) 3,
                SMN(count) 4,
                SMN(format) GL_FLOAT,
                SMN(stride) sizeof(Vertex3D),
                SMN(offset) (int32) offsetof(Vertex3D, color)
            };
        } break;
        case GPU_ATTRIBUTE_TYPE_VERTEX_3D_NORMAL: {
            attr.data[0] = {
                SMN(location) 0,
                SMN(count) 3,
                SMN(format) GL_FLOAT,
                SMN(stride) sizeof(Vertex3DNormal),
                SMN(offset) (int32) offsetof(Vertex3DNormal, position)
            };

            attr.data[1] = {
                SMN(location) 1,
                SMN(count) 3,
                SMN(format) GL_FLOAT,
                SMN(stride) sizeof(Vertex3DNormal),
                SMN(offset) (int32) offsetof(Vertex3DNormal, normal)
            };
        } break;
        case GPU_ATTRIBUTE_TYPE_VERTEX_3D_COLOR: {
            attr.data[0] = {
                SMN(location) 0,
                SMN(count) 3,
                SMN(format) GL_FLOAT,
                SMN(stride) sizeof(Vertex3DColor),
                SMN(offset) (int32) offsetof(Vertex3DColor, position)
            };

            attr.data[1] = {
                SMN(location) 1,
                SMN(count) 4,
                SMN(format) GL_FLOAT,
                SMN(stride) sizeof(Vertex3DColor),
                SMN(offset) (int32) offsetof(Vertex3DColor, color)
            };
        } break;
        case GPU_ATTRIBUTE_TYPE_VERTEX_3D_TEXTURE_COLOR: {
            attr.data[0] = {
                SMN(location) 0,
                SMN(count) 3,
                SMN(format) GL_FLOAT,
                SMN(stride) sizeof(Vertex3DTextureColor),
                SMN(offset) (int32) offsetof(Vertex3DTextureColor, position)
            };

            attr.data[1] = {
                SMN(location) 1,
                SMN(count) 2,
                SMN(format) GL_FLOAT,
                SMN(stride) sizeof(Vertex3DTextureColor),
                SMN(offset) (int32) offsetof(Vertex3DTextureColor, tex_coord)
            };

            attr.data[2] = {
                SMN(location) 2,
                SMN(count) 4,
                SMN(format) GL_UNSIGNED_BYTE, // 0xRRGGBBAA -> vec4(a, b, g, r) on little endian, the shader swizzles
                SMN(stride) sizeof(Vertex3DTextureColor),
                SMN(offset) (int32) offsetof(Vertex3DTextureColor, color),
                SMN(integer) false,
                SMN(normalized) true
            };
        } break;
        case GPU_ATTRIBUTE_TYPE_VERTEX_3D_SAMPLER_TEXTURE_COLOR: {
            attr.data[0] = {
                SMN(location) 0,
                SMN(count) 3,
                SMN(format) GL_FLOAT,
                SMN(stride) sizeof(Vertex3DSamplerTextureColor),
                SMN(offset) (int32) offsetof(Vertex3DSamplerTextureColor, position)
            };

            attr.data[1] = {
                SMN(location) 1,
                SMN(count) 1,
                SMN(format) GL_INT, // converted to float, the shader rounds it back to int
                SMN(stride) sizeof(Vertex3DSamplerTextureColor),
                SMN(offset) (int32) offsetof(Vertex3DSamplerTextureColor, sampler)
            };

            attr.data[2] = {
                SMN(location) 2,
                SMN(count) 2,
                SMN(format) GL_FLOAT,
                SMN(stride) sizeof(Vertex3DSamplerTextureColor),
                SMN(offset) (int32) offsetof(Vertex3DSamplerTextureColor, tex_coord)
            };

            attr.data[3] = {
                SMN(location) 3,
                SMN(count) 4,
                SMN(format) GL_UNSIGNED_BYTE, // 0xRRGGBBAA -> vec4(a, b, g, r) on little endian, the shader swizzles
                SMN(stride) sizeof(Vertex3DSamplerTextureColor),
                SMN(offset) (int32) offsetof(Vertex3DSamplerTextureColor, color),
                SMN(integer) false,
                SMN(normalized) true
            };
        } break;
        case GPU_ATTRIBUTE_TYPE_VERTEX_2D_TEXTURE: {
            attr.data[0] = {
                SMN(location) 0,
                SMN(count) 2,
                SMN(format) GL_FLOAT,
                SMN(stride) sizeof(Vertex2DTexture),
                SMN(offset) (int32) offsetof(Vertex2DTexture, position)
            };

            attr.data[1] = {
                SMN(location) 1,
                SMN(count) 2,
                SMN(format) GL_FLOAT,
                SMN(stride) sizeof(Vertex2DTexture),
                SMN(offset) (int32) offsetof(Vertex2DTexture, tex_coord)
            };
        } break;
        case GPU_ATTRIBUTE_TYPE_VERTEX_2D_SAMPLER_TEXTURE_COLOR: {
            attr.data[0] = {
                SMN(location) 0,
                SMN(count) 2,
                SMN(format) GL_FLOAT,
                SMN(stride) sizeof(Vertex2DSamplerTextureColor),
                SMN(offset) (int32) offsetof(Vertex2DSamplerTextureColor, position)
            };

            attr.data[1] = {
                SMN(location) 1,
                SMN(count) 1,
                SMN(format) GL_INT, // converted to float, the shader rounds it back to int
                SMN(stride) sizeof(Vertex2DSamplerTextureColor),
                SMN(offset) (int32) offsetof(Vertex2DSamplerTextureColor, sampler)
            };

            attr.data[2] = {
                SMN(location) 2,
                SMN(count) 2,
                SMN(format) GL_FLOAT,
                SMN(stride) sizeof(Vertex2DSamplerTextureColor),
                SMN(offset) (int32) offsetof(Vertex2DSamplerTextureColor, tex_coord)
            };

            attr.data[3] = {
                SMN(location) 3,
                SMN(count) 4,
                SMN(format) GL_UNSIGNED_BYTE, // 0xRRGGBBAA -> vec4(a, b, g, r) on little endian, the shader swizzles
                SMN(stride) sizeof(Vertex2DSamplerTextureColor),
                SMN(offset) (int32) offsetof(Vertex2DSamplerTextureColor, color),
                SMN(integer) false,
                SMN(normalized) true
            };
        } break;
        default:
            UNREACHABLE();
    };

    return attr;
}

/**
 * Creates a pipeline from its cache file or compiles + caches it. All pipelines are created here.
 *
 * @param Pipeline*                                 pipeline        Pipeline to create
 * @param const OpenglPipelineSource*               source          Shaders
 * @param const OpenglDescriptorSetLayoutBinding*   bindings        Uniforms (explicit locations)
 * @param int32                                     binding_count   Amount of uniforms
 * @param BufferMemory*                             mem             Memory for the driver binary
 * @param bool                                      fatal           false = errors are not asserted (e.g. hot reload)
 * @param bool                                      is_cache_only   Don't compile the shaders if the pipeline isn't cached
 * @param bool*                                     is_cached       Result: created from the cache file
 *
 * @return bool false = the pipeline couldn't be created, pipeline->id is 0 then
 */
inline
bool gpuapi_pipeline_create(
    Pipeline* const __restrict pipeline,
    const OpenglPipelineSource* const __restrict source,
    const OpenglDescriptorSetLayoutBinding* const __restrict bindings, int32 binding_count,
    BufferMemory* const __restrict mem,
    bool fatal,
    bool is_cache_only,
    bool* const __restrict is_cached
) NO_EXCEPT
{
    const uint64 key = opengl_pipeline_cache_key(source);

    pipeline->id = key ? opengl_pipeline_cache_load(source->label, key, mem) : 0;
    *is_cached = pipeline->id != 0;

    if (!pipeline->id && is_cache_only) {
        return false;
    }

    if (!pipeline->id) {
        // -1 = the pipeline doesn't have this stage
        int32 shaders[SHADER_TYPE_SIZE];
        for (int32 i = 0; i < SHADER_TYPE_SIZE; ++i) {
            shaders[i] = source->shaders[i]
                ? (int32) gpuapi_shader_make(
                    source->is_compute ? GL_COMPUTE_SHADER : gpuapi_shader_type_index((ShaderType) (i + 1)),
                    source->shaders[i], fatal, source->defines
                )
                : -1;
        }

        // Deletes the shaders
        pipeline->id = source->is_compute
            ? gpuapi_pipeline_compute_make(shaders[0], fatal)
            : gpuapi_pipeline_make(shaders[0], shaders[1], shaders[2], fatal);
    }

    if (!pipeline->id) {
        return false;
    }

    if (binding_count) {
        const char* sources[SHADER_TYPE_SIZE];
        int32 source_count = 0;
        for (int32 i = 0; i < SHADER_TYPE_SIZE; ++i) {
            if (source->shaders[i]) {
                sources[source_count++] = source->shaders[i];
            }
        }

        if (!gpuapi_descriptor_set_layout_create(pipeline, bindings, binding_count, sources, source_count, fatal)) {
            glDeleteProgram(pipeline->id);
            pipeline->id = 0;

            return false;
        }
    }

    if (key && !*is_cached) {
        opengl_pipeline_cache_store(source->label, key, pipeline->id, mem);
    }

    return true;
}

/**
 * Loads the shaders of a pipeline from the asset archives (temporary, not part of the asset management system)
 * and creates the pipeline (cached, see gpuapi_pipeline_create())
 *
 * @param const AssetArchive*               asset_archives  Archives
 * @param T*                                mem             Temporary memory
 * @param Pipeline*                         pipeline        Pipeline to create
 * @param const int32*                      shader_ids      Shader asset per ShaderType, -1 terminated
 * @param OpenglDescriptorSetLayoutBinding* bindings        Uniforms (explicit locations)
 * @param int32                             binding_count   Amount of uniforms
 * @param const char*                       label           Name of the pipeline, unique (name of the cache file)
 * @param bool                              fatal           false = errors are not asserted (e.g. hot reload)
 * @param const char*                       defines         Optional source inserted after the #version line of every stage
 *                                                          (variants of one shader), NULL = none
 * @param bool                              is_compute      Compute pipeline (only one shader)
 *
 * @return bool false if a shader couldn't be loaded/compiled/linked (only if !fatal), pipeline->id is 0 then
 */
template <typename T>
bool cmd_pipeline_load_sync(
    const AssetArchive* const __restrict asset_archives,
    T* const __restrict mem,
    Pipeline* const __restrict pipeline,
    const int32* __restrict shader_ids,
    const OpenglDescriptorSetLayoutBinding* __restrict bindings, int32 binding_count,
    const char* const __restrict label,
    bool fatal = true,
    const char* const __restrict defines = NULL,
    bool is_compute = false
) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_CMD_SHADER_LOAD_SYNC, (char *) NULL, PROFILE_FLAG_SHOULD_LOG);

    OpenglPipelineSource source = {};
    source.label = label;
    source.defines = defines;
    source.is_compute = is_compute;

    Asset* shader_assets[SHADER_TYPE_SIZE] = {};
    bool success = true;

    for (int32 i = 0; i < SHADER_TYPE_SIZE && shader_ids[i] >= 0; ++i) {
        if (!shader_ids[i]) {
            continue;
        }

        shader_assets[i] = asset_archive_asset_load(
            &asset_archives[ARCHIVE_ID_FROM_ASSET_ID(shader_ids[i])],
            shader_ids[i],
            NULL,
            mem
        );

        if (!shader_assets[i]) {
            ASSERT_TRUE(!fatal);
            success = false;

            continue;
        }

        source.shaders[i] = (const char *) shader_assets[i]->self;
        shader_assets[i]->state |= ASSET_MEMORY_STATE_RAM_GC | ASSET_MEMORY_STATE_VRAM_GC;
    }

    if (success) {
        // Not the memory of the background compilation, it can run at the same time
        BufferMemory binary = {};
        buffer_alloc(&binary, OPENGL_PIPELINE_BINARY_SIZE, OPENGL_PIPELINE_BINARY_SIZE);

        MAYBE_UNUSED const uint64 start = time_mu();
        bool is_cached = false;
        success = gpuapi_pipeline_create(pipeline, &source, bindings, binding_count, &binary, fatal, false, &is_cached);
        LOG_1("[PERF] Pipeline %s: %n us %s", label, (int64) (time_mu() - start), is_cached ? "cached" : "compiled");

        buffer_free(&binary);
    } else {
        pipeline->id = 0;
    }

    // We don't need the shader any longer in memory
    for (int32 i = 0; i < SHADER_TYPE_SIZE; ++i) {
        if (shader_assets[i]) {
            chunk_free_elements(mem, (byte *) shader_assets[i], shader_assets[i]->chunk_count);
        }
    }

    return success;
}

/**
 * Creates the pipeline again from the current shaders of the asset archives (hot reload)
 *
 * The new pipeline only replaces the current pipeline if all shaders compile + link and
 * all uniforms exist, otherwise the current pipeline stays as it is.
 * The uniform values are not taken over (the caller has to set the uniforms that are only set once)
 *
 * @param const char*                       label           Name of the pipeline, unique (name of the cache file)
 * @param const char*                       defines         Optional source after the #version line
 * @param bool                              is_compute      Compute pipeline (only one shader)
 *
 * @return bool true if the pipeline was replaced
 */
template <typename T>
bool cmd_pipeline_reload_sync(
    const AssetArchive* const __restrict asset_archives,
    T* const __restrict mem,
    Pipeline* const __restrict pipeline,
    const int32* __restrict shader_ids,
    const OpenglDescriptorSetLayoutBinding* __restrict bindings, int32 binding_count,
    const char* const __restrict label,
    const char* const __restrict defines = NULL,
    bool is_compute = false
) NO_EXCEPT
{
    Pipeline next = {};
    if (!cmd_pipeline_load_sync(asset_archives, mem, &next, shader_ids, bindings, binding_count, label, false, defines, is_compute)) {
        return false;
    }

    if (pipeline->id) {
        glDeleteProgram(pipeline->id);
    }

    *pipeline = next;

    return true;
}

/**
 * Creates a pipeline if it doesn't exist yet or replaces it (hot reload)
 * Stalls the calling thread, see cmd_pipeline_setup() (PipelineCompiler.h) for the pipelines of a scene
 *
 * @param const AssetArchive*               asset_archives  Archives
 * @param T*                                mem             Temporary memory
 * @param Pipeline*                         pipeline        Pipeline
 * @param const int32*                      shader_ids      Shader asset ids, -1 terminated
 * @param OpenglDescriptorSetLayoutBinding* bindings        Uniforms
 * @param int32                             binding_count   Amount of uniforms
 * @param const char*                       label           Debug label
 * @param bool                              reload          false = only creates the pipeline if it doesn't exist yet,
 *                                                          true = the new pipeline replaces the current pipeline if it compiles
 * @param const char*                       defines         Optional source after the #version line (shader variants), NULL = none
 *
 * @return bool false if the reload failed (the current pipeline is still used)
 */
template <typename T>
inline
bool cmd_pipeline_setup_sync(
    const AssetArchive* const __restrict asset_archives,
    T* const __restrict mem,
    Pipeline* const __restrict pipeline,
    const int32* const __restrict shader_ids,
    OpenglDescriptorSetLayoutBinding* const __restrict bindings, int32 binding_count,
    const char* const __restrict label,
    bool reload,
    const char* const __restrict defines = NULL
) NO_EXCEPT
{
    if (reload) {
        if (!cmd_pipeline_reload_sync(asset_archives, mem, pipeline, shader_ids, bindings, binding_count, label, defines)) {
            return false;
        }
    } else if (!pipeline->id) {
        cmd_pipeline_load_sync(asset_archives, mem, pipeline, shader_ids, bindings, binding_count, label, true, defines);
    } else {
        return true;
    }

    LABEL_GPU_API(pipeline->id, GL_PROGRAM, label);

    return true;
}

/**
 * Same as cmd_pipeline_setup_sync for a compute pipeline (one shader, explicit uniform locations)
 *
 * @param const AssetArchive*   asset_archives  Archives
 * @param T*                    mem             Temporary memory
 * @param Pipeline*             pipeline        Pipeline
 * @param int32                 shader_id       Shader asset id
 * @param const char*           label           Debug label
 * @param bool                  reload          false = only creates the pipeline if it doesn't exist yet,
 *                                              true = the new pipeline replaces the current pipeline if it compiles
 * @param const char*           defines         Optional source after the #version line, NULL = none
 *
 * @return bool false if the pipeline couldn't be created (a current pipeline is still used)
 */
template <typename T>
inline
bool cmd_pipeline_compute_setup_sync(
    const AssetArchive* const __restrict asset_archives,
    T* const __restrict mem,
    Pipeline* const __restrict pipeline,
    int32 shader_id,
    const char* const __restrict label,
    bool reload,
    const char* const __restrict defines = NULL
) NO_EXCEPT
{
    const int32 shader_ids[] = { shader_id, -1 };
    if (reload) {
        if (!cmd_pipeline_reload_sync(asset_archives, mem, pipeline, shader_ids, NULL, 0, label, defines, true)) {
            return false;
        }
    } else if (!pipeline->id) {
        if (!cmd_pipeline_load_sync(asset_archives, mem, pipeline, shader_ids, NULL, 0, label, true, defines, true)) {
            return false;
        }
    } else {
        return true;
    }

    LABEL_GPU_API(pipeline->id, GL_PROGRAM, label);

    return true;
}

#endif
