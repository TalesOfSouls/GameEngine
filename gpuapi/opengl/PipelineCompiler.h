/**
 * Creates OpenGL pipelines in the background (no stall of the render thread)
 *
 * The drivers compile + link on the calling thread, large shaders need many seconds. Therefore one job of the thread
 * pool compiles all queued pipelines, one after the other. It has its own context, which shares the programs with the
 * context of the render thread. The context is only created once, the job makes it active while it is running.
 * Some drivers (e.g. Intel) postpone a large part of the compilation until the first draw call
 * -> the job also draws once with every pipeline (into its own 1x1 framebuffer).
 *
 * Usage, any scene (render thread):
 *      OpenglPipelineBatch batch = opengl_pipeline_batch(&compiler);
 *      cmd_pipeline_setup(archives, mem, &pipeline, ..., &batch);              // for every pipeline of the scene
 *      if (!batch.pending) { all required pipelines exist }                    // otherwise call it again next frame
 *      if (batch.pending_optional) { the optional pipelines are still missing } // can be rendered without them
 *
 *      The same calls with a preload batch only start the compilation, e.g. while the previous scene is still active.
 *
 * The pipelines are cached (PipelineCache.h), only missing or outdated ones are compiled.
 *
 * Some drivers block the whole process while they compile (OpenglPipelineCompiler::is_blocking), also with another context
 * -> a preload batch only loads cached pipelines there, the others are compiled once the scene is requested. The optional
 * pipelines are also required then, otherwise the new scene would freeze instead of the scene switch.
 *
 * Without a shared context the batch creates one pipeline per call on the render thread.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_OPENGL_PIPELINE_COMPILER_H
#define COMS_GPUAPI_OPENGL_PIPELINE_COMPILER_H

#include "../../stdlib/Stdlib.h"
#include "../../memory/BufferMemory.cpp"
#include "../../thread/Spinlock.h"
#include "../../thread/ThreadPool.cpp"
#include "../../utils/StringUtils.h"
#include "PipelineCache.h"
#include "ShaderUtils.h"

// Pipelines that are compiled or wait for their scene at the same time
#define OPENGL_PIPELINE_JOB_MAX 96

// Shader sources of the queued pipelines
#define OPENGL_PIPELINE_SOURCE_SIZE (2 * 1024 * 1024)

// Pipelines a batch queues per call (loads the shader files)
#define OPENGL_PIPELINE_SUBMIT_MAX 4

// Dummy buffer for the first draw call, all buffers read 0
#define OPENGL_PIPELINE_WARMUP_BUFFER_SIZE (64 * 1024)
#define OPENGL_PIPELINE_WARMUP_BINDINGS 16

enum OpenglPipelineJobState : uint32 {
    OPENGL_PIPELINE_JOB_STATE_FREE,
    OPENGL_PIPELINE_JOB_STATE_QUEUED,
    OPENGL_PIPELINE_JOB_STATE_RUNNING,

    // The program belongs to the job until the render thread takes it
    OPENGL_PIPELINE_JOB_STATE_DONE,
    OPENGL_PIPELINE_JOB_STATE_FAILED,

    // is_cache_only: there is no valid cache file, nothing was compiled
    OPENGL_PIPELINE_JOB_STATE_UNCACHED,
};

struct OpenglPipelineJob {
    // Changed with the lock of the compiler
    OpenglPipelineJobState state;

    // The shaders changed while the job is running -> the result is deleted
    bool is_outdated;

    // Don't compile the shaders if the pipeline isn't cached
    bool is_cache_only;

    // Lower = first, same priority = in the order of the submits
    byte priority;
    uint32 order;

    // Identify the job (defines = address of the literal)
    int32 shader_ids[SHADER_TYPE_SIZE + 1];
    const char* defines;

    // The shaders are part of OpenglPipelineCompiler::sources
    OpenglPipelineSource source;

    // Input: names of the bindings, output: id + binding locations
    Pipeline pipeline;
    int32 binding_count;
};

// Resources of the first draw call, framebuffers + vertex arrays aren't shared between contexts
struct OpenglPipelineWarmup {
    uint32 vao;
    uint32 fbo;
    uint32 textures[2];
    uint32 buffer;
};

struct OpenglPipelineCompiler {
    // Settings (opengl_pipeline_compiler_init())
    Window* window;
    ThreadPool* pool;

    // Context + memory exist, created by the first pipeline
    bool is_ready;

    // No shared context -> everything is compiled on the render thread
    bool is_unsupported;

    // The driver blocks the render thread while it compiles on another thread
    bool is_blocking;

    // Protects the jobs + is_active
    spinlock32 lock;

    // The pool job is queued or running, there is never more than one (= one context)
    bool is_active;

    // The pool job ends after the current pipeline
    atomic<int32> is_stopping;

    // Shares its objects with the context of the render thread, only active while the pool job is running
    void* context;
    OpenglPipelineWarmup warmup;

    uint32 order;

    BufferMemory sources;

    // Driver binary (cache), only used by the pool job
    BufferMemory binary;

    OpenglPipelineJob jobs[OPENGL_PIPELINE_JOB_MAX];
};

struct OpenglPipelineBatch {
    OpenglPipelineCompiler* compiler;

    // Only starts the compilation, the pipelines aren't changed
    bool is_preload;

    // Remaining shaders that are loaded/compiled by this call
    int32 submit_budget;
    int32 sync_budget;

    // Result: pipelines that don't exist yet (preload: that aren't queued yet)
    int32 pending;
    int32 pending_optional;
};

/**
 * Sets the settings of the compiler, the context is created by the first pipeline
 *
 * @param OpenglPipelineCompiler*   compiler    Compiler
 * @param Window*                   window      Window with the context of the render thread
 * @param ThreadPool*               pool        Thread pool, one of its threads compiles the pipelines
 *
 * @return void
 */
static inline
void opengl_pipeline_compiler_init(
    OpenglPipelineCompiler* const __restrict compiler,
    Window* const __restrict window,
    ThreadPool* const __restrict pool
) NO_EXCEPT
{
    compiler->window = window;
    compiler->pool = pool;

    // The compilation occupies a thread for many seconds, the render thread may wait for other jobs
    compiler->is_unsupported = pool->size < 2;
}

/**
 * Checks if the driver blocks all threads of the process while it compiles
 *
 * The Intel driver for windows waits in glUseProgram/SwapBuffers until the link of another context is done
 * (e.g. UHD 620, 27.20.100.8681: ~10 s for a large shader)
 *
 * @return bool
 */
static inline
bool opengl_pipeline_driver_is_blocking() NO_EXCEPT
{
    #if _WIN32
        const char* const vendor = (const char *) glGetString(GL_VENDOR);

        return vendor && str_find(vendor, "Intel");
    #else
        return false;
    #endif
}

/**
 * Creates the pipeline of a job (pool job)
 *
 * @param OpenglPipelineJob*            job         Job
 * @param BufferMemory*                 mem         Memory for the driver binary
 *
 * @return OpenglPipelineJobState DONE, FAILED or UNCACHED
 */
static inline
OpenglPipelineJobState opengl_pipeline_job_run(
    OpenglPipelineJob* const __restrict job,
    BufferMemory* const __restrict mem
) NO_EXCEPT
{
    const uint64 start = time_mu();

    OpenglDescriptorSetLayoutBinding bindings[ARRAY_COUNT(job->pipeline.descriptor_set_layout)];
    memcpy(bindings, job->pipeline.descriptor_set_layout, sizeof(bindings));

    bool is_cached = false;
    if (!gpuapi_pipeline_create(
        &job->pipeline, &job->source, bindings, job->binding_count, mem, false, job->is_cache_only, &is_cached
    )) {
        return job->is_cache_only && !is_cached ? OPENGL_PIPELINE_JOB_STATE_UNCACHED : OPENGL_PIPELINE_JOB_STATE_FAILED;
    }

    const uint64 created = time_mu();

    // First draw call, no compute pipelines: they could write to any resource
    if (!job->source.is_compute) {
        glUseProgram(job->pipeline.id);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glUseProgram(0);
    }

    // The render thread may only use the program after all commands of this context are done
    glFinish();

    const GLenum error = glGetError();
    LOG_TRUE_1(error != GL_NO_ERROR, "[WARNING] Pipeline %s: error %d of the first draw call", job->source.label, (int32) error);

    LOG_1(
        "[PERF] Pipeline %s: %n us %s, %n us first draw call",
        job->source.label, (int64) (created - start), is_cached ? "cached" : "compiled", (int64) (time_mu() - created)
    );

    return OPENGL_PIPELINE_JOB_STATE_DONE;
}

// Takes the next job (in the order of the priorities), NULL = none
static inline
OpenglPipelineJob* opengl_pipeline_job_next(OpenglPipelineCompiler* const compiler) NO_EXCEPT
{
    SpinlockGuard guard(&compiler->lock);

    OpenglPipelineJob* next = NULL;
    for (int32 i = 0; i < OPENGL_PIPELINE_JOB_MAX; ++i) {
        OpenglPipelineJob* const job = &compiler->jobs[i];
        if (job->state == OPENGL_PIPELINE_JOB_STATE_QUEUED
            && (!next || job->priority < next->priority || (job->priority == next->priority && job->order < next->order))
        ) {
            next = job;
        }
    }

    if (next) {
        next->state = OPENGL_PIPELINE_JOB_STATE_RUNNING;
    }

    return next;
}

// Ends the pool job if there is no more work, the lock makes sure that a new pipeline isn't missed
static inline
bool opengl_pipeline_worker_end(OpenglPipelineCompiler* const compiler) NO_EXCEPT
{
    SpinlockGuard guard(&compiler->lock);
    if (!compiler->is_stopping.load()) {
        for (int32 i = 0; i < OPENGL_PIPELINE_JOB_MAX; ++i) {
            if (compiler->jobs[i].state == OPENGL_PIPELINE_JOB_STATE_QUEUED) {
                return false;
            }
        }
    }

    compiler->is_active = false;

    return true;
}

static inline
void opengl_pipeline_job_finish(OpenglPipelineCompiler* const __restrict compiler, OpenglPipelineJob* const __restrict job, OpenglPipelineJobState state) NO_EXCEPT
{
    uint32 outdated = 0;
    {
        SpinlockGuard guard(&compiler->lock);
        if (job->is_outdated) {
            outdated = job->pipeline.id;
            job->state = OPENGL_PIPELINE_JOB_STATE_FREE;
        } else {
            job->state = state;
        }
    }

    if (outdated) {
        glDeleteProgram(outdated);
    }
}

static inline
void opengl_pipeline_warmup_create(OpenglPipelineWarmup* const __restrict warmup, BufferMemory* const __restrict mem) NO_EXCEPT
{
    glCreateVertexArrays(1, &warmup->vao);
    glBindVertexArray(warmup->vao);

    // Same formats as the scene framebuffer: some drivers compile a shader again for another format
    glCreateTextures(GL_TEXTURE_2D, 2, warmup->textures);
    glTextureStorage2D(warmup->textures[0], 1, GL_SRGB8_ALPHA8, 1, 1);
    glTextureStorage2D(warmup->textures[1], 1, GL_DEPTH24_STENCIL8, 1, 1);
    glCreateFramebuffers(1, &warmup->fbo);
    glNamedFramebufferTexture(warmup->fbo, GL_COLOR_ATTACHMENT0, warmup->textures[0], 0);
    glNamedFramebufferTexture(warmup->fbo, GL_DEPTH_STENCIL_ATTACHMENT, warmup->textures[1], 0);
    glBindFramebuffer(GL_FRAMEBUFFER, warmup->fbo);
    glViewport(0, 0, 1, 1);
    glEnable(GL_FRAMEBUFFER_SRGB);
    glEnable(GL_DEPTH_TEST);

    // The shaders must not read random memory (e.g. as the length of a loop)
    glCreateBuffers(1, &warmup->buffer);
    memset(mem->memory, 0, OPENGL_PIPELINE_WARMUP_BUFFER_SIZE);
    glNamedBufferData(warmup->buffer, OPENGL_PIPELINE_WARMUP_BUFFER_SIZE, mem->memory, GL_STATIC_DRAW);

    int32 uniform_max = 0;
    int32 storage_max = 0;
    glGetIntegerv(GL_MAX_UNIFORM_BUFFER_BINDINGS, &uniform_max);
    glGetIntegerv(GL_MAX_SHADER_STORAGE_BUFFER_BINDINGS, &storage_max);
    for (int32 i = 0; i < OPENGL_PIPELINE_WARMUP_BINDINGS; ++i) {
        if (i < uniform_max) {
            glBindBufferRange(GL_UNIFORM_BUFFER, (GLuint) i, warmup->buffer, 0, 16 * 1024);
        }

        if (i < storage_max) {
            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, (GLuint) i, warmup->buffer);
        }
    }
}

/**
 * Compiles the queued pipelines (thread pool job, arg = OpenglPipelineCompiler*)
 */
static
void opengl_pipeline_worker(void* arg) NO_EXCEPT
{
    OpenglPipelineCompiler* const compiler = (OpenglPipelineCompiler *) ((ThreadPoolJob *) arg)->arg;

    do {
        const bool has_context = opengl_shared_context_bind(compiler->window, compiler->context);
        LOG_TRUE_1(!has_context, "[ERROR] The shared opengl context can't be used, the render thread compiles the pipelines");

        if (has_context && !compiler->warmup.vao) {
            opengl_pipeline_warmup_create(&compiler->warmup, &compiler->binary);
        }

        while (!compiler->is_stopping.load()) {
            OpenglPipelineJob* const job = opengl_pipeline_job_next(compiler);
            if (!job) {
                break;
            }

            opengl_pipeline_job_finish(
                compiler, job,
                has_context ? opengl_pipeline_job_run(job, &compiler->binary) : OPENGL_PIPELINE_JOB_STATE_FAILED
            );
        }

        // The next pool job may run on another thread
        opengl_shared_context_unbind(compiler->window);
    } while (!opengl_pipeline_worker_end(compiler));
}

// Starts the pool job if there is work and it isn't running
static inline
void opengl_pipeline_worker_start(OpenglPipelineCompiler* const compiler) NO_EXCEPT
{
    {
        SpinlockGuard guard(&compiler->lock);
        if (compiler->is_active || compiler->is_stopping.load()) {
            return;
        }

        compiler->is_active = true;
    }

    ThreadPoolJob job = {};
    job.func = opengl_pipeline_worker;
    job.arg = compiler;

    if (!thread_pool_add_work(compiler->pool, &job)) {
        // The queue is full, the next frame tries it again
        SpinlockGuard guard(&compiler->lock);
        compiler->is_active = false;
    }
}

/**
 * Creates the shared context (render thread, its context must be active)
 *
 * @param OpenglPipelineCompiler* compiler Compiler
 *
 * @return bool false = not possible, the pipelines must be compiled by the render thread
 */
static inline
bool opengl_pipeline_compiler_start(OpenglPipelineCompiler* const compiler) NO_EXCEPT
{
    if (compiler->is_ready) {
        return true;
    }

    if (compiler->is_unsupported || !compiler->window) {
        return false;
    }

    compiler->context = opengl_shared_context_create(compiler->window);
    if (!compiler->context) {
        LOG_1("[WARNING] No shared opengl context, the pipelines are compiled by the render thread");
        compiler->is_unsupported = true;

        return false;
    }

    compiler->is_blocking = opengl_pipeline_driver_is_blocking();

    spinlock_init(&compiler->lock);
    memset(compiler->jobs, 0, sizeof(compiler->jobs));
    buffer_alloc(&compiler->sources, OPENGL_PIPELINE_SOURCE_SIZE, OPENGL_PIPELINE_SOURCE_SIZE);
    buffer_alloc(&compiler->binary, OPENGL_PIPELINE_BINARY_SIZE, OPENGL_PIPELINE_BINARY_SIZE);
    compiler->warmup = {};
    compiler->is_stopping.store(0);
    compiler->is_active = false;
    compiler->is_ready = true;

    LOG_1("[INFO] Opengl pipelines are compiled in the background");

    return true;
}

/**
 * Drops all pipelines that nobody took yet, e.g. the shaders were reloaded (needs an active context)
 *
 * @param OpenglPipelineCompiler* compiler Compiler
 *
 * @return void
 */
static inline
void opengl_pipeline_compiler_invalidate(OpenglPipelineCompiler* const compiler) NO_EXCEPT
{
    if (!compiler->is_ready) {
        return;
    }

    uint32 programs[OPENGL_PIPELINE_JOB_MAX];
    int32 count = 0;
    {
        SpinlockGuard guard(&compiler->lock);
        for (int32 i = 0; i < OPENGL_PIPELINE_JOB_MAX; ++i) {
            OpenglPipelineJob* const job = &compiler->jobs[i];
            if (job->state == OPENGL_PIPELINE_JOB_STATE_RUNNING) {
                // Deleted by the pool job
                job->is_outdated = true;
                continue;
            }

            if (job->state == OPENGL_PIPELINE_JOB_STATE_DONE) {
                programs[count++] = job->pipeline.id;
            }

            job->state = OPENGL_PIPELINE_JOB_STATE_FREE;
        }
    }

    for (int32 i = 0; i < count; ++i) {
        glDeleteProgram(programs[i]);
    }
}

/**
 * Ends the pool job + releases everything, the next pipeline creates it again
 *
 * A driver can't be interrupted -> a running compilation has to end first (many seconds for large shaders).
 * The render thread must not use the compiler at the same time.
 *
 * @param OpenglPipelineCompiler*   compiler    Compiler
 * @param uint64                    wait_ms     Maximum time to wait, 0 = only checks (call it again later)
 * @param bool                      has_context The context of the render thread is active on the calling thread
 *
 * @return bool false = the pool job is still running. The code of the library + the main context must stay alive
 */
static inline
bool opengl_pipeline_compiler_stop(OpenglPipelineCompiler* const compiler, uint64 wait_ms, bool has_context) NO_EXCEPT
{
    if (!compiler->is_ready) {
        return true;
    }

    compiler->is_stopping.store(1);

    const uint64 start = time_mu();
    while (true) {
        {
            SpinlockGuard guard(&compiler->lock);
            if (!compiler->is_active) {
                break;
            }
        }

        if ((time_mu() - start) / 1000 >= wait_ms) {
            return false;
        }

        thread_usleep(1000);
    }

    // The shared objects can be deleted by both contexts
    if (has_context || opengl_shared_context_bind(compiler->window, compiler->context)) {
        opengl_pipeline_compiler_invalidate(compiler);

        // The framebuffer + vertex array are released with their context
        glDeleteTextures(2, compiler->warmup.textures);
        glDeleteBuffers(1, &compiler->warmup.buffer);

        if (!has_context) {
            opengl_shared_context_unbind(compiler->window);
        }
    }

    opengl_shared_context_delete(compiler->window, compiler->context);
    compiler->context = NULL;
    buffer_free(&compiler->sources);
    buffer_free(&compiler->binary);
    compiler->is_ready = false;

    return true;
}

/**
 * Creates a batch, see top of the file
 *
 * @param OpenglPipelineCompiler*   compiler    Compiler
 * @param bool                      is_preload  Only start the compilation
 *
 * @return OpenglPipelineBatch
 */
static inline
OpenglPipelineBatch opengl_pipeline_batch(OpenglPipelineCompiler* const compiler, bool is_preload = false) NO_EXCEPT
{
    OpenglPipelineBatch batch = {};
    batch.compiler = compiler;
    batch.is_preload = is_preload;
    batch.submit_budget = OPENGL_PIPELINE_SUBMIT_MAX;
    batch.sync_budget = 1;

    return batch;
}

// Only the render thread adds jobs + removes finished ones -> the job stays valid
static inline
OpenglPipelineJob* opengl_pipeline_job_find(
    OpenglPipelineCompiler* const __restrict compiler,
    const int32* const __restrict shader_ids,
    const char* const defines,
    OpenglPipelineJobState* const __restrict state
) NO_EXCEPT
{
    SpinlockGuard guard(&compiler->lock);

    for (int32 i = 0; i < OPENGL_PIPELINE_JOB_MAX; ++i) {
        OpenglPipelineJob* const job = &compiler->jobs[i];
        if (job->state == OPENGL_PIPELINE_JOB_STATE_FREE || job->is_outdated || job->defines != defines) {
            continue;
        }

        for (int32 j = 0; job->shader_ids[j] == shader_ids[j]; ++j) {
            if (shader_ids[j] < 0) {
                *state = job->state;

                return job;
            }
        }
    }

    return NULL;
}

static inline
void opengl_pipeline_job_free(OpenglPipelineCompiler* const __restrict compiler, OpenglPipelineJob* const __restrict job) NO_EXCEPT
{
    SpinlockGuard guard(&compiler->lock);
    job->state = OPENGL_PIPELINE_JOB_STATE_FREE;
}

/**
 * Queues a pipeline (render thread)
 *
 * The shaders are loaded here -> the pool job doesn't depend on the archives (they can be reloaded)
 *
 * @return bool false = not possible at the moment, try again later
 */
template <typename T>
bool opengl_pipeline_submit(
    OpenglPipelineCompiler* const __restrict compiler,
    const AssetArchive* const __restrict asset_archives,
    T* const __restrict mem,
    const int32* const __restrict shader_ids,
    const OpenglDescriptorSetLayoutBinding* const __restrict bindings, int32 binding_count,
    const char* const __restrict label,
    const char* const defines,
    bool is_compute,
    byte priority,
    bool is_cache_only
) NO_EXCEPT
{
    ASSERT_TRUE(binding_count <= MEMBER_ARRAY_COUNT(Pipeline, descriptor_set_layout));

    OpenglPipelineJob* job = NULL;
    {
        SpinlockGuard guard(&compiler->lock);
        bool is_used = false;
        for (int32 i = 0; i < OPENGL_PIPELINE_JOB_MAX; ++i) {
            const OpenglPipelineJobState state = compiler->jobs[i].state;
            is_used |= state == OPENGL_PIPELINE_JOB_STATE_QUEUED || state == OPENGL_PIPELINE_JOB_STATE_RUNNING;
            if (!job && state == OPENGL_PIPELINE_JOB_STATE_FREE) {
                job = &compiler->jobs[i];
            }
        }

        // Nobody reads the sources
        if (!is_used) {
            compiler->sources.head = compiler->sources.memory;
        }
    }

    if (!job) {
        return false;
    }

    // Free jobs are only used by this thread
    memset(job, 0, sizeof(*job));
    byte* const sources_start = compiler->sources.head;

    int32 count = 0;
    for (; shader_ids[count] >= 0; ++count) {
        ASSERT_TRUE(count < SHADER_TYPE_SIZE);
        job->shader_ids[count] = shader_ids[count];
        if (!shader_ids[count]) {
            continue;
        }

        Asset* const asset = asset_archive_asset_load(
            &asset_archives[ARCHIVE_ID_FROM_ASSET_ID(shader_ids[count])], shader_ids[count], NULL, mem
        );
        if (!asset) {
            compiler->sources.head = sources_start;

            return false;
        }

        const size_t length = str_length((const char *) asset->self);
        const bool fits = length < (size_t) (compiler->sources.end - compiler->sources.head);
        if (fits) {
            memcpy(compiler->sources.head, asset->self, length);
            compiler->sources.head[length] = '\0';
            job->source.shaders[count] = (const char *) compiler->sources.head;
            compiler->sources.head += length + 1;
        }

        chunk_free_elements(mem, (byte *) asset, asset->chunk_count);

        if (!fits) {
            // Some pipelines have to be finished first
            compiler->sources.head = sources_start;

            return false;
        }
    }

    job->shader_ids[count] = -1;
    job->defines = defines;
    job->source.label = label;
    job->source.defines = defines;
    job->source.is_compute = is_compute;
    job->is_cache_only = is_cache_only;
    job->priority = priority;
    job->order = compiler->order++;
    job->binding_count = binding_count;
    if (binding_count) {
        memcpy(job->pipeline.descriptor_set_layout, bindings, sizeof(*bindings) * binding_count);
    }

    {
        SpinlockGuard guard(&compiler->lock);
        job->state = OPENGL_PIPELINE_JOB_STATE_QUEUED;
    }

    opengl_pipeline_worker_start(compiler);

    return true;
}

enum OpenglPipelineBatchResult : byte {
    // Nothing to do or the pipeline was created in the background
    OPENGL_PIPELINE_BATCH_RESULT_OK,
    OPENGL_PIPELINE_BATCH_RESULT_PENDING,

    // The render thread has to compile the pipeline
    OPENGL_PIPELINE_BATCH_RESULT_SYNC,
};

template <typename T>
OpenglPipelineBatchResult opengl_pipeline_batch_update(
    OpenglPipelineBatch* const __restrict batch,
    const AssetArchive* const __restrict asset_archives,
    T* const __restrict mem,
    Pipeline* const __restrict pipeline,
    const int32* const __restrict shader_ids,
    const OpenglDescriptorSetLayoutBinding* const __restrict bindings, int32 binding_count,
    const char* const __restrict label,
    const char* const defines,
    bool is_compute,
    bool is_optional
) NO_EXCEPT
{
    if (pipeline->id) {
        return OPENGL_PIPELINE_BATCH_RESULT_OK;
    }

    OpenglPipelineCompiler* const compiler = batch->compiler;
    if (!opengl_pipeline_compiler_start(compiler)) {
        if (batch->is_preload) {
            return OPENGL_PIPELINE_BATCH_RESULT_OK;
        }

        if (batch->sync_budget <= 0) {
            // Also required if it is optional: it would stall the scene later
            ++batch->pending;

            return OPENGL_PIPELINE_BATCH_RESULT_PENDING;
        }

        --batch->sync_budget;

        return OPENGL_PIPELINE_BATCH_RESULT_SYNC;
    }

    OpenglPipelineJobState state = OPENGL_PIPELINE_JOB_STATE_FREE;
    OpenglPipelineJob* job = opengl_pipeline_job_find(compiler, shader_ids, defines, &state);

    if (job && state == OPENGL_PIPELINE_JOB_STATE_UNCACHED && !batch->is_preload) {
        // The scene needs it now -> compiled
        opengl_pipeline_job_free(compiler, job);
        job = NULL;
    }

    if (!job) {
        const bool is_submitted = !compiler->is_stopping.load()
            && batch->submit_budget > 0
            && opengl_pipeline_submit(
                compiler, asset_archives, mem, shader_ids, bindings, binding_count, label, defines, is_compute, is_optional,
                batch->is_preload && compiler->is_blocking
            );
        --batch->submit_budget;

        if (batch->is_preload && is_submitted) {
            return OPENGL_PIPELINE_BATCH_RESULT_OK;
        }
    } else if (batch->is_preload) {
        return OPENGL_PIPELINE_BATCH_RESULT_OK;
    } else if (state == OPENGL_PIPELINE_JOB_STATE_DONE) {
        *pipeline = job->pipeline;
        opengl_pipeline_job_free(compiler, job);
        LABEL_GPU_API(pipeline->id, GL_PROGRAM, label);

        return OPENGL_PIPELINE_BATCH_RESULT_OK;
    } else if (state == OPENGL_PIPELINE_JOB_STATE_FAILED) {
        // Reports the error the same way as every other pipeline
        opengl_pipeline_job_free(compiler, job);

        return OPENGL_PIPELINE_BATCH_RESULT_SYNC;
    }

    if (state == OPENGL_PIPELINE_JOB_STATE_QUEUED) {
        opengl_pipeline_worker_start(compiler);
    }

    if (is_optional && !compiler->is_blocking) {
        ++batch->pending_optional;
    } else {
        ++batch->pending;
    }

    return OPENGL_PIPELINE_BATCH_RESULT_PENDING;
}

/**
 * Creates a pipeline in the background if it doesn't exist yet or replaces it (hot reload)
 *
 * @param const AssetArchive*               asset_archives  Archives
 * @param T*                                mem             Temporary memory
 * @param Pipeline*                         pipeline        Pipeline, id = 0 until it is ready
 * @param const int32*                      shader_ids      Shader asset ids, -1 terminated
 * @param OpenglDescriptorSetLayoutBinding* bindings        Uniforms
 * @param int32                             binding_count   Amount of uniforms
 * @param const char*                       label           Name of the pipeline, unique (name of the cache file)
 * @param bool                              reload          true = the pipeline is compiled immediately and replaces the
 *                                                          current pipeline if it compiles
 * @param OpenglPipelineBatch*              batch           Batch, NULL = compiled immediately
 * @param const char*                       defines         Optional literal after the #version line (shader variants), NULL = none
 * @param bool                              is_optional     The scene can be rendered without the pipeline, compiled last
 *
 * @return bool false if the reload failed (the current pipeline is still used)
 */
template <typename T>
inline
bool cmd_pipeline_setup(
    const AssetArchive* const __restrict asset_archives,
    T* const __restrict mem,
    Pipeline* const __restrict pipeline,
    const int32* const __restrict shader_ids,
    OpenglDescriptorSetLayoutBinding* const __restrict bindings, int32 binding_count,
    const char* const __restrict label,
    bool reload,
    OpenglPipelineBatch* const __restrict batch,
    const char* const __restrict defines = NULL,
    bool is_optional = false
) NO_EXCEPT
{
    if (reload && is_optional && !pipeline->id) {
        // Still compiled in the background (opengl_pipeline_compiler_invalidate() dropped the old shaders)
        return true;
    }

    if (!reload && batch && opengl_pipeline_batch_update(
        batch, asset_archives, mem, pipeline, shader_ids, bindings, binding_count, label, defines, false, is_optional
    ) != OPENGL_PIPELINE_BATCH_RESULT_SYNC) {
        return true;
    }

    return cmd_pipeline_setup_sync(asset_archives, mem, pipeline, shader_ids, bindings, binding_count, label, reload, defines);
}

/**
 * Same as cmd_pipeline_setup for a compute pipeline (one shader, explicit uniform locations)
 */
template <typename T>
inline
bool cmd_pipeline_compute_setup(
    const AssetArchive* const __restrict asset_archives,
    T* const __restrict mem,
    Pipeline* const __restrict pipeline,
    int32 shader_id,
    const char* const __restrict label,
    bool reload,
    OpenglPipelineBatch* const __restrict batch,
    const char* const __restrict defines = NULL,
    bool is_optional = false
) NO_EXCEPT
{
    if (reload && is_optional && !pipeline->id) {
        return true;
    }

    const int32 shader_ids[] = { shader_id, -1 };
    if (!reload && batch && opengl_pipeline_batch_update(
        batch, asset_archives, mem, pipeline, shader_ids, NULL, 0, label, defines, true, is_optional
    ) != OPENGL_PIPELINE_BATCH_RESULT_SYNC) {
        return true;
    }

    return cmd_pipeline_compute_setup_sync(asset_archives, mem, pipeline, shader_id, label, reload, defines);
}

#endif
