#include "llama.h"
#include "llama-batch.h"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <thread>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#endif

using Clock = std::chrono::steady_clock;
struct Test { std::string name, prompt; };
struct Result { std::string name, completion; double firstMs = 0, totalMs = 0, tokensPerSecond = 0; int tokens = 0; };

static void setTokens(llama_batch_ext *batch, const llama_token *tokens, int32_t count, llama_pos start) {
    llama_batch_ext_clear(batch);
    for (int32_t i = 0; i < count; ++i) {
        const int32_t index = llama_batch_ext_add_token(batch, 0, tokens[i]);
        const llama_pos position = start + i;
        llama_batch_ext_set_pos(batch, index, &position);
    }
    llama_batch_ext_set_output_logits(batch, count - 1, true);
}

static double peakMemoryMb() {
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS_EX m{}; m.cb = sizeof(m);
    if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&m), sizeof(m)))
        return double(m.PeakWorkingSetSize) / 1024.0 / 1024.0;
#endif
    return 0;
}
static std::vector<llama_token> tokenize(const llama_vocab *vocab, const std::string &text) {
    int count = -llama_tokenize(vocab, text.data(), text.size(), nullptr, 0, true, true);
    std::vector<llama_token> out(std::max(0, count));
    if (count && llama_tokenize(vocab, text.data(), text.size(), out.data(), out.size(), true, true) < 0) out.clear();
    return out;
}
static Result run(llama_model *model, const Test &test, int maxTokens, int threads) {
    const llama_vocab *vocab = llama_model_get_vocab(model);
    auto input = tokenize(vocab, test.prompt);
    llama_context_params cp = llama_context_default_params();
    cp.n_ctx = std::max<int>(2048, int(input.size()) + maxTokens + 8);
    cp.n_batch = std::max<int>(512, int(input.size()));
    cp.n_threads = threads; cp.n_threads_batch = threads; cp.no_perf = false;
    llama_context *ctx = llama_init_from_model(model, cp);
    Result result; result.name = test.name;
    if (!ctx || input.empty()) return result;
    llama_sampler *sampler = llama_sampler_init_greedy();
    auto start = Clock::now();
    llama_batch_ext *batch = llama_batch_ext_init(ctx);
    setTokens(batch, input.data(), input.size(), 0);
    if (llama_process(ctx, LLAMA_PROCESS_TYPE_DECODE, batch)) {
        llama_batch_ext_free(batch); llama_sampler_free(sampler); llama_free(ctx); return result;
    }
    for (int i = 0; i < maxTokens; ++i) {
        llama_token token = llama_sampler_sample(sampler, ctx, -1);
        if (llama_vocab_is_eog(vocab, token)) break;
        if (!result.tokens) result.firstMs = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
        char buffer[512]; int size = llama_token_to_piece(vocab, token, buffer, sizeof(buffer), 0, true);
        if (size > 0) result.completion.append(buffer, size);
        ++result.tokens;
        setTokens(batch, &token, 1, input.size() + i);
        if (llama_process(ctx, LLAMA_PROCESS_TYPE_DECODE, batch)) break;
    }
    result.totalMs = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    result.tokensPerSecond = result.tokens / std::max(0.001, result.totalMs / 1000.0);
    llama_batch_ext_free(batch); llama_sampler_free(sampler); llama_free(ctx);
    return result;
}
static std::string fenced(std::string text) {
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) text.pop_back();
    return "```python\n" + text + "\n```";
}
static std::string validUtf8(const std::string &text) {
    std::string out;
    for (size_t i = 0; i < text.size();) {
        const auto c = static_cast<unsigned char>(text[i]);
        size_t count = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 0;
        bool ok = count && i + count <= text.size();
        for (size_t j = 1; ok && j < count; ++j) ok = (static_cast<unsigned char>(text[i + j]) & 0xC0) == 0x80;
        if (ok) { out.append(text, i, count); i += count; }
        else { out += "\xEF\xBF\xBD"; ++i; }
    }
    return out;
}
static std::string specialPiece(const llama_vocab *vocab, llama_token token) {
    if (token == LLAMA_TOKEN_NULL) return {};
    char buffer[128];
    const int size = llama_token_to_piece(vocab, token, buffer, sizeof(buffer), 0, true);
    return size > 0 ? std::string(buffer, size) : std::string{};
}
static std::string namedPiece(const llama_vocab *vocab, const char *name) {
    for (llama_token token = 0; token < llama_vocab_n_tokens(vocab); ++token) {
        const char *text = llama_vocab_get_text(vocab, token);
        if (text && std::string(text) == name) return specialPiece(vocab, token);
    }
    return {};
}
int main(int argc, char **argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8); SetConsoleCP(CP_UTF8);
#endif
    if (argc < 2) {
        std::cout << u8"ModelTester: перетащите файл .gguf на ModelTester.exe\n"
                     u8"или запустите: ModelTester.exe model.gguf [report.md]\n";
        std::cin.get(); return 2;
    }
    llama_log_set([](ggml_log_level, const char *, void *) {}, nullptr);
    llama_backend_init();
    const auto loadStart = Clock::now();
    llama_model_params mp = llama_model_default_params(); mp.n_gpu_layers = 0;
    llama_model *model = llama_model_load_from_file(argv[1], mp);
    if (!model) { std::cerr << "Cannot load model\n"; return 1; }
    const double loadMs = std::chrono::duration<double, std::milli>(Clock::now() - loadStart).count();
    const int threads = std::max(1u, std::thread::hardware_concurrency() / 2);
    const llama_vocab *vocab = llama_model_get_vocab(model);
    auto fimPre = specialPiece(vocab, llama_vocab_fim_pre(vocab));
    auto fimSuf = specialPiece(vocab, llama_vocab_fim_suf(vocab));
    auto fimMid = specialPiece(vocab, llama_vocab_fim_mid(vocab));
    if (fimPre.empty()) fimPre = namedPiece(vocab, "<|fim_prefix|>");
    if (fimSuf.empty()) fimSuf = namedPiece(vocab, "<|fim_suffix|>");
    if (fimMid.empty()) fimMid = namedPiece(vocab, "<|fim_middle|>");
    const auto fim = fimPre + "def clamp(value, low, high):\n    " + fimSuf +
                     "\n\nprint(clamp(10, 0, 5))" + fimMid;
    const std::vector<Test> tests{
        {"function", "def fibonacci(n):\n    \"\"\"Return first n Fibonacci numbers.\"\"\"\n    "},
        {"list", "numbers = [1, 2, 3, 4, 5]\nsquares = "},
        {"exception", "def safe_divide(a, b):\n    try:\n        return a / b\n    except "},
        {"russian_comment", u8"# Функция возвращает сумму всех четных чисел в списке\ndef sum_even(numbers):\n    "},
        {"russian_comment_only", u8"# Проверяем, что пользователь ввел положительное число\n"},
        {"string", "name = input('Name: ')\nmessage = f'Hello, "},
        {"fim", fimPre.empty() || fimSuf.empty() || fimMid.empty()
                    ? "def clamp(value, low, high):\n    " : fim}
    };
    std::vector<Result> results;
    for (const auto &test : tests) {
        auto result = run(model, test, 48, threads);
        std::cout << "\n[" << result.name << "] " << result.firstMs << " ms, " << result.tokensPerSecond << " tok/s\n" << result.completion << "\n";
        results.push_back(std::move(result));
    }
    const double peak = peakMemoryMb();
    const auto modelMb = double(std::filesystem::file_size(argv[1])) / 1024.0 / 1024.0;
    std::filesystem::path reportPath = argc > 2 ? std::filesystem::path(argv[2])
        : std::filesystem::path(argv[1]).parent_path() / (std::filesystem::path(argv[1]).stem().string() + "-results.md");
    {
        std::ofstream out(reportPath, std::ios::binary);
        double minFirst = 1e9, maxFirst = 0;
        for (const auto &r : results) { minFirst = std::min(minFirst, r.firstMs); maxFirst = std::max(maxFirst, r.firstMs); }
        out << "# Tiny StarCoder Python — local C++ benchmark\n\n"
            << "- Backend: llama.cpp CPU, deterministic greedy decoding\n"
            << "- Model file: " << std::fixed << std::setprecision(1) << modelMb << " MB\n"
            << "- Model load: " << loadMs << " ms\n- Peak working set: " << peak << " MB\n"
            << "- Threads: " << threads << "\n\n";
        for (const auto &r : results)
            out << "## " << r.name << "\n\nFirst token: " << r.firstMs << " ms; speed: " << r.tokensPerSecond
                << " token/s; generated: " << r.tokens << ".\n\n" << fenced(validUtf8(r.completion)) << "\n\n";
        out << "## Сводка\n\nПервый токен: " << minFirst << "–" << maxFirst
            << " мс. Пиковая память процесса: " << peak
            << " МБ. Оцените корректность продолжений выше перед интеграцией модели.\n";
    }
    llama_model_free(model); llama_backend_free();
    std::cout << "\nload_ms=" << loadMs << " peak_mb=" << peak << " model_mb=" << modelMb
              << "\nreport=" << reportPath.string() << "\n";
    return 0;
}
