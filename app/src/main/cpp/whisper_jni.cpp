// SPDX-License-Identifier: GPL-3.0-or-later
#include <android/log.h>
#include <asm/hwcap.h>
#include <sys/auxv.h>
#include <jni.h>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "ggml-backend.h"
#include "whisper.h"
#include "whisper_core.h"

// The transcription itself lives in whisper_core.cpp, shared with the benchmark tool. Text goes back to Kotlin as UTF-8
// bytes (a JSON object): segment boundaries can split multi-byte characters, which NewStringUTF() does not tolerate.
namespace {
void log_to_android(ggml_log_level level, const char *text, void *) {
    // Only warnings and errors by default; informational lines (including which processor variant was loaded) at INFO.
    const int priority = level == GGML_LOG_LEVEL_ERROR ? ANDROID_LOG_ERROR
                       : level == GGML_LOG_LEVEL_WARN  ? ANDROID_LOG_WARN
                                                       : ANDROID_LOG_INFO;
    __android_log_print(priority, "ggml", "%s", text);
}

// Reads a PCM16 mono 16 kHz WAV file into floats, streaming from disk so the samples are never held in the Kotlin heap.
// Returns an error message or "" on success. Uses memcpy for multi-byte reads to avoid misaligned access on ARM.
std::string read_wav(const std::string &path, std::vector<float> *out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return "cannot open the file";
    auto u16 = [](const char *p) {
        uint16_t v;
        memcpy(&v, p, 2);
        return v;
    };
    auto u32 = [](const char *p) {
        uint32_t v;
        memcpy(&v, p, 4);
        return v;
    };
    char header[12];
    in.read(header, 12);
    if (in.gcount() != 12) return "file too short";
    if (std::string(header, 4) != "RIFF" || std::string(header + 8, 4) != "WAVE") return "not a WAV file";
    bool have_format = false;
    while (in) {
        char chunk_header[8];
        in.read(chunk_header, 8);
        if (in.gcount() != 8) break;
        const std::string id(chunk_header, 4);
        const uint32_t size = u32(chunk_header + 4);
        if (id == "fmt ") {
            if (size < 16) return "fmt chunk too short";
            char fmt[16];
            in.read(fmt, 16);
            if (in.gcount() != 16) return "cannot read fmt chunk";
            const uint16_t audio_format = u16(fmt);
            const uint16_t channels = u16(fmt + 2);
            const uint32_t rate = u32(fmt + 4);
            const uint16_t bits = u16(fmt + 14);
            if (audio_format != 1 || channels != 1 || rate != 16000 || bits != 16)
                return "expected PCM16 mono at 16 kHz";
            have_format = true;
            in.seekg(size - 16, std::ios::cur);
        } else if (id == "data") {
            if (!have_format) return "data before format";
            const size_t chunk = 8192;
            std::vector<char> buffer(chunk + 1);  // +1 for carry byte
            size_t remaining = size;
            int carry = -1;  // -1 = no carry, 0-255 = a pending low byte
            while (remaining > 0 && in) {
                const size_t start = carry >= 0 ? 1 : 0;
                const size_t to_read = std::min(remaining, chunk - start);
                in.read(buffer.data() + start, to_read);
                const size_t bytes_read = in.gcount();
                if (bytes_read == 0) break;
                const size_t total = bytes_read + start;
                const size_t samples = total / 2;
                out->reserve(out->size() + samples);
                for (size_t i = 0; i < samples; i++) {
                    int16_t s;
                    if (start == 1 && i == 0) {
                        // First sample: carry byte is low, buffer[1] is high
                        const uint16_t v = static_cast<uint16_t>(carry) |
                                           (static_cast<uint16_t>(static_cast<unsigned char>(buffer[1])) << 8);
                        s = static_cast<int16_t>(v);
                    } else {
                        // In both branches, sample i lives at buffer[2i..2i+1]
                        // (when start==1, sample 0 was the carry sample, so sample i>=1 is at buffer[2i..2i+1])
                        memcpy(&s, buffer.data() + i * 2, 2);
                    }
                    out->push_back(s / 32768.0f);
                }
                // Save leftover byte as carry for the next read
                carry = (total & 1) ? static_cast<unsigned char>(buffer[total - 1]) : -1;
                remaining -= bytes_read;
            }
            if (remaining != 0) return "truncated data chunk";
            return "";
        } else {
            in.seekg(size, std::ios::cur);
        }
        if (size & 1) in.seekg(1, std::ios::cur);  // chunks are word-aligned
    }
    return "no data chunk";
}
}  // namespace

extern "C" {

// Loads the processor-specific CPU backend that suits this phone. ggml can choose by itself
// (ggml_backend_load_all_from_path), but on the Pixel 10 it picks the SVE2 variant, which is about twice as slow as
// the plain NEON variant with the i8mm instructions (the SVE vectors are only 128 bits wide there). So the choice is
// made here, from the capabilities the kernel reports, in this order of preference, and the first library that loads
// is used. The baseline variant runs on every 64-bit ARM phone.
JNIEXPORT void JNICALL
Java_be_sequr_voicenotes_WhisperBridge_nativeLoadBackends(JNIEnv *env, jobject, jstring dir) {
    whisper_log_set(log_to_android, nullptr);
    ggml_log_set(log_to_android, nullptr);

    const unsigned long hwcap = getauxval(AT_HWCAP);
    const unsigned long hwcap2 = getauxval(AT_HWCAP2);
    const bool dotprod = hwcap & HWCAP_ASIMDDP;
    const bool fp16 = hwcap & HWCAP_ASIMDHP;
    const bool i8mm = hwcap2 & HWCAP2_I8MM;
    __android_log_print(ANDROID_LOG_INFO, "voicenotes", "cpu: dotprod=%d fp16=%d i8mm=%d", dotprod, fp16, i8mm);

    std::vector<const char *> order;
    if (dotprod && fp16 && i8mm) order.push_back("android_armv8.6_1");
    if (dotprod && fp16) order.push_back("android_armv8.2_2");
    if (dotprod) order.push_back("android_armv8.2_1");
    order.push_back("android_armv8.0_1");

    const char *base = env->GetStringUTFChars(dir, nullptr);
    if (base == nullptr) {
        env->ThrowNew(env->FindClass("java/lang/OutOfMemoryError"), "GetStringUTFChars failed");
        return;
    }
    const std::string baseDir(base);
    env->ReleaseStringUTFChars(dir, base);
    for (const char *variant : order) {
        const std::string path = baseDir + "/libggml-cpu-" + variant + ".so";
        if (ggml_backend_load(path.c_str()) != nullptr) {
            __android_log_print(ANDROID_LOG_INFO, "voicenotes", "CPU backend: %s", variant);
            break;
        }
    }
}

JNIEXPORT jlong JNICALL
Java_be_sequr_voicenotes_WhisperBridge_nativeInit(JNIEnv *env, jobject, jstring modelPath) {
    const char *path_chars = env->GetStringUTFChars(modelPath, nullptr);
    if (path_chars == nullptr) {
        env->ThrowNew(env->FindClass("java/lang/OutOfMemoryError"), "GetStringUTFChars failed");
        return 0;
    }
    const std::string path(path_chars);
    env->ReleaseStringUTFChars(modelPath, path_chars);
    whisper_context_params params = whisper_context_default_params();
    params.use_gpu = false;
    whisper_context *ctx = whisper_init_from_file_with_params(path.c_str(), params);
    return reinterpret_cast<jlong>(ctx);
}

// Transcribes one note: speech check, window sizing, language detection among `preferred`, beam search.
// `wavPath` is the absolute path to a 16 kHz mono PCM16 WAV file, read by read_wav above so the samples never
// pass through the Kotlin heap. `vadModelPath` may be null to skip the speech check.
// Returns vn::to_json(result) as UTF-8 bytes. Throws IOException on read errors.
JNIEXPORT jbyteArray JNICALL
Java_be_sequr_voicenotes_WhisperBridge_nativeTranscribeNote(JNIEnv *env, jobject, jlong handle, jstring wavPath,
                                                      jstring language, jobjectArray preferred,
                                                      jstring vadModelPath, jint threads) {
    try {
        auto *ctx = reinterpret_cast<whisper_context *>(handle);
        vn::Options options;
        options.threads = threads;
        auto to_string = [&](jstring s) {
            const char *c = env->GetStringUTFChars(s, nullptr);
            if (c == nullptr) {
                env->ThrowNew(env->FindClass("java/lang/OutOfMemoryError"), "GetStringUTFChars failed");
                return std::string();
            }
            std::string out(c);
            env->ReleaseStringUTFChars(s, c);
            return out;
        };
        options.language = to_string(language);
        const jsize count = env->GetArrayLength(preferred);
        for (jsize i = 0; i < count; i++) {
            auto code = (jstring) env->GetObjectArrayElement(preferred, i);
            options.preferred.push_back(to_string(code));
            env->DeleteLocalRef(code);
        }
        if (vadModelPath != nullptr) options.vad_model_path = to_string(vadModelPath);

        // Copy the path to a std::string first so ReleaseStringUTFChars is always called,
        // even if read_wav throws.
        const char *path_chars = env->GetStringUTFChars(wavPath, nullptr);
        if (path_chars == nullptr) {
            env->ThrowNew(env->FindClass("java/lang/OutOfMemoryError"), "GetStringUTFChars failed");
            return nullptr;
        }
        const std::string path(path_chars);
        env->ReleaseStringUTFChars(wavPath, path_chars);

        std::vector<float> pcm;
        const std::string error = read_wav(path, &pcm);
        if (!error.empty()) {
            __android_log_print(ANDROID_LOG_ERROR, "voicenotes", "cannot read WAV: %s", error.c_str());
            jclass cls = env->FindClass("java/io/IOException");
            if (cls != nullptr) env->ThrowNew(cls, error.c_str());
            return nullptr;
        }

        const std::string json = vn::to_json(vn::run(ctx, pcm, options));
        jbyteArray out = env->NewByteArray(static_cast<jsize>(json.size()));
        if (out == nullptr) {
            env->ThrowNew(env->FindClass("java/lang/OutOfMemoryError"), "NewByteArray failed");
            return nullptr;
        }
        env->SetByteArrayRegion(out, 0, static_cast<jsize>(json.size()), reinterpret_cast<const jbyte *>(json.data()));
        return out;
    } catch (const std::exception &e) {
        jclass cls = env->FindClass("java/lang/RuntimeException");
        if (cls != nullptr) env->ThrowNew(cls, e.what());
        return nullptr;
    } catch (...) {
        jclass cls = env->FindClass("java/lang/RuntimeException");
        if (cls != nullptr) env->ThrowNew(cls, "Unknown native error");
        return nullptr;
    }
}

JNIEXPORT void JNICALL
Java_be_sequr_voicenotes_WhisperBridge_nativeFree(JNIEnv *, jobject, jlong handle) {
    whisper_free(reinterpret_cast<whisper_context *>(handle));
}

}
