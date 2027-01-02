/*
 * GNU LGPL v3 with AI Restrictions
 * Copyright (c) 2026-present, Henri Michelon
 *
 * This software is licensed under the GNU Lesser General Public
 * License version 3 (LGPL v3), with additional restrictions
 * prohibiting its use for training or improving artificial
 * intelligence and machine learning systems.
 *
 * Commercial use, modification, and redistribution are permitted,
 * subject to the terms and conditions of the license.
 *
 * This software is provided "AS IS", without warranty of any kind.
 *
 * See the LICENSE file at the root of this repository for
 * the complete license terms and conditions.
 */

module;
#include <curl/curl.h>
#include <mbedtls/sha256.h>
#include <miniz.h>
#ifdef __linux__
#include <lzma.h>
#endif

module etabli.edit.sources.lsp_server_installer;

import etabli.process_runner;

namespace etabli::edit {
    namespace {
        struct NativePackage {
            std::string_view name;
            std::string_view asset;
            std::string_view sha256;
        };

#if defined(_WIN32) && (defined(_M_ARM64) || defined(__aarch64__))
        constexpr std::string_view DART_PLATFORM{"windows-arm64"};
        constexpr NativePackage PACKAGES[]{
            {"slangd",
             "shader-slang/slang/releases/download/v2026.23.1/slang-2026.23.1-windows-aarch64.zip",
             "4107778886d39bea591dcb11cb74a2cb9ad85416fd76511489fa1c4d7b359c6a"},
            {"superhtml",
             "kristoff-it/superhtml/releases/download/v0.7.0/aarch64-windows.zip",
             "359223875d104386f7fed2ace844bf70540073ce1d5c24a6fff232a2cdcb563f"},
        };
#elif defined(_WIN32) && (defined(_M_X64) || defined(__x86_64__))
        constexpr std::string_view DART_PLATFORM{"windows-x64"};
        constexpr NativePackage PACKAGES[]{
            {"clangd",
             "clangd/clangd/releases/download/22.1.6/clangd-windows-22.1.6.zip",
             "ce54f16e0b4fd76d450eeda9664420b195360b73febcfe40e661108fa57f2ce1"},
            {"slangd",
             "shader-slang/slang/releases/download/v2026.23.1/slang-2026.23.1-windows-x86_64.zip",
             "88957ecbd51e0c45f6eab1c884138dc8a8f77a7f6b8963c9f01931a12e2eca43"},
            {"superhtml",
             "kristoff-it/superhtml/releases/download/v0.7.0/x86_64-windows.zip",
             "1ecb8d701ee01a837c6664707e49328821b660c28a5da82edbbb4e3639afccdc"},
        };
#elif defined(__linux__) && defined(__aarch64__)
        constexpr std::string_view DART_PLATFORM{"linux-arm64"};
        constexpr NativePackage PACKAGES[]{
            {"slangd",
             "shader-slang/slang/releases/download/v2026.23.1/slang-2026.23.1-linux-aarch64-glibc-2.28.zip",
             "0d492f7256431c77743264e98f15439c0615aba8dc2cf6c580ec775aa27a020e"},
            {"superhtml",
             "kristoff-it/superhtml/releases/download/v0.7.0/aarch64-linux.tar.xz",
             "9fa2ed1ec830464c38929531693e7129ae6df3ccb1bb3f01fec3322ed5759fc5"},
        };
#elif defined(__linux__) && defined(__x86_64__)
        constexpr std::string_view DART_PLATFORM{"linux-x64"};
        constexpr NativePackage PACKAGES[]{
            {"clangd",
             "clangd/clangd/releases/download/22.1.6/clangd-linux-22.1.6.zip",
             "a9c77443af2e447ed467e84771848d3a6ac1c56f84bcfcde717e66318de77cfa"},
            {"slangd",
             "shader-slang/slang/releases/download/v2026.23.1/slang-2026.23.1-linux-x86_64-glibc-2.28.zip",
             "969d4c99c17d80347fbc0a8fbde8e18734537a78064d2a8e9011d93d498af693"},
            {"superhtml",
             "kristoff-it/superhtml/releases/download/v0.7.0/x86_64-linux-musl.tar.xz",
             "b75c6eeef539416096eac38729ee54e5f3b248f039cab4f57660f29a88742f68"},
        };
#else
        constexpr std::string_view DART_PLATFORM;
        constexpr std::array<NativePackage, 0> PACKAGES{};
#endif

        std::string utf8(const std::filesystem::path &path) {
            const auto value = path.u8string();
            return {value.begin(), value.end()};
        }

        std::filesystem::path cacheDirectory() {
#ifdef _WIN32
            if (const auto local = _wgetenv(L"LOCALAPPDATA"); local && *local) {
                return std::filesystem::path{local} / "etabli" / "lsp";
            }
#else
            if (const auto cache = std::getenv("XDG_CACHE_HOME"); cache && std::filesystem::path{cache}.is_absolute()) {
                return std::filesystem::path{cache} / "etabli" / "lsp";
            }
            if (const auto home = std::getenv("HOME"); home && *home) {
                return std::filesystem::path{home} / ".cache" / "etabli" / "lsp";
            }
#endif
            return {};
        }

        std::filesystem::path executableName(std::string_view name) {
#ifdef _WIN32
            return std::string{name} + ".exe";
#else
            return name;
#endif
        }

        std::vector<std::string> commandIn(
            const std::string &name,
            const std::filesystem::path &directory,
            const std::filesystem::path &node) {
            std::error_code error;
            if (name == "pylsp") {
#ifdef _WIN32
                const auto python = directory / "venv" / "Scripts" / "python.exe";
                const auto package = directory / "venv" / "Lib" / "site-packages" / "pylsp" / "__main__.py";
#else
                const auto python = directory / "venv" / "bin" / "python";
                const auto package = directory / "venv" / "bin" / "pylsp";
#endif
                if (std::filesystem::is_regular_file(python, error) &&
                    std::filesystem::is_regular_file(package, error)) {
                    return {utf8(python), "-m", "pylsp"};
                }
                return {};
            }
            if (name == "typescript-language-server") {
                const auto cli = directory / "node_modules" / name / "lib" / "cli.mjs";
                if (!node.empty() && std::filesystem::is_regular_file(cli, error)) {
                    return {utf8(node), utf8(cli)};
                }
                return {};
            }
            const auto executable = executableName(name);
            const auto bin = directory / "bin" / executable;
            if (std::filesystem::is_regular_file(bin, error)) {
                return {utf8(bin)};
            }
            return std::filesystem::is_regular_file(directory / executable, error)
                       ? std::vector{utf8(directory / executable)}
                       : std::vector<std::string>{};
        }

        std::string download(
            const std::string &url,
            const std::filesystem::path &file,
            const std::size_t limit,
            std::stop_token stop) {
            static const auto initialized = curl_global_init(CURL_GLOBAL_DEFAULT);
            if (initialized != CURLE_OK) {
                throw std::runtime_error{"could not initialize HTTPS"};
            }
            std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl{curl_easy_init(), curl_easy_cleanup};
            std::ofstream output{file, std::ios::binary};
            if (!curl || !output) {
                throw std::runtime_error{"could not prepare download"};
            }
            mbedtls_sha256_context digest;
            mbedtls_sha256_init(&digest);
            const auto freeDigest = std::unique_ptr<mbedtls_sha256_context, decltype(&mbedtls_sha256_free)>{
                &digest,
                mbedtls_sha256_free};
            if (mbedtls_sha256_starts(&digest, 0) != 0) {
                throw std::runtime_error{"could not initialize checksum"};
            }

            struct Download {
                std::ofstream &output;
                mbedtls_sha256_context &digest;
                std::size_t remaining;
            } transfer{output, digest, limit};

            curl_easy_setopt(curl.get(), CURLOPT_URL, url.c_str());
            curl_easy_setopt(curl.get(), CURLOPT_FOLLOWLOCATION, 1L);
            curl_easy_setopt(curl.get(), CURLOPT_REDIR_PROTOCOLS_STR, "https");
            curl_easy_setopt(curl.get(), CURLOPT_FAILONERROR, 1L);
            curl_easy_setopt(curl.get(), CURLOPT_CONNECTTIMEOUT, 20L);
            curl_easy_setopt(curl.get(), CURLOPT_TIMEOUT, 300L);
            curl_easy_setopt(curl.get(), CURLOPT_NOSIGNAL, 1L);
            curl_easy_setopt(curl.get(), CURLOPT_MAXFILESIZE_LARGE, static_cast<curl_off_t>(limit));
            curl_easy_setopt(curl.get(), CURLOPT_NOPROGRESS, 0L);
            curl_easy_setopt(curl.get(), CURLOPT_XFERINFODATA, &stop);
            curl_easy_setopt(
                curl.get(),
                CURLOPT_XFERINFOFUNCTION,
                +[](void *data, curl_off_t, curl_off_t, curl_off_t, curl_off_t) -> int {
                    return static_cast<std::stop_token *>(data)->stop_requested();
                });
            curl_easy_setopt(curl.get(), CURLOPT_WRITEDATA, &transfer);
            curl_easy_setopt(
                curl.get(),
                CURLOPT_WRITEFUNCTION,
                +[](char *data, std::size_t size, std::size_t count, void *target) -> std::size_t {
                    auto &transfer = *static_cast<Download *>(target);
                    const auto length = size * count;
                    if (length > transfer.remaining ||
                        mbedtls_sha256_update(
                            &transfer.digest,
                            reinterpret_cast<const unsigned char *>(data),
                            length) != 0 ||
                        !transfer.output.write(data, static_cast<std::streamsize>(length))) {
                        return 0;
                    }
                    transfer.remaining -= length;
                    return length;
                });
            const auto result = curl_easy_perform(curl.get());
            if (result != CURLE_OK) {
                throw std::runtime_error{curl_easy_strerror(result)};
            }
            output.close();
            std::array<unsigned char, 32> checksum{};
            if (!output || mbedtls_sha256_finish(&digest, checksum.data()) != 0) {
                throw std::runtime_error{"could not finish download"};
            }
            std::string hex;
            for (const auto byte : checksum) {
                hex += std::format("{:02x}", byte);
            }
            return hex;
        }

        std::filesystem::path archiveDestination(
            const std::filesystem::path &directory,
            std::string_view name) {
            const auto relative = std::filesystem::path{std::u8string{name.begin(), name.end()}};
            if (name.empty() || name.contains(':') || name.contains('\\') || relative.has_root_path() ||
                std::ranges::any_of(relative, [](const auto &part) { return part == ".."; })) {
                throw std::runtime_error{"invalid server archive path"};
            }
            const auto destination = directory / relative;
            std::filesystem::create_directories(destination.parent_path());
            return destination;
        }

        void setPermissions(
            const std::filesystem::path &destination,
            unsigned mode,
            const std::string &name) {
#ifndef _WIN32
            if (destination.filename() == executableName(name) || (mode & 0111) != 0) {
                std::filesystem::permissions(
                    destination,
                    std::filesystem::perms::owner_exec,
                    std::filesystem::perm_options::add);
            }
#endif
        }

        void extractZip(
            const std::filesystem::path &file,
            const std::filesystem::path &directory,
            const std::string &name,
            std::stop_token stop) {
            std::ifstream input{file, std::ios::binary};
            mz_zip_archive zip{};
            zip.m_pIO_opaque = &input;
            zip.m_pRead = +[](void *opaque, mz_uint64 offset, void *buffer, std::size_t size) -> std::size_t {
                auto &file = *static_cast<std::ifstream *>(opaque);
                file.clear();
                file.seekg(static_cast<std::streamoff>(offset));
                file.read(static_cast<char *>(buffer), static_cast<std::streamsize>(size));
                return static_cast<std::size_t>(file.gcount());
            };
            if (!input || !mz_zip_reader_init(&zip, std::filesystem::file_size(file), 0)) {
                throw std::runtime_error{"could not open server ZIP archive"};
            }
            const auto closeZip = std::unique_ptr<mz_zip_archive, decltype(&mz_zip_reader_end)>{
                &zip,
                mz_zip_reader_end};

            constexpr auto limit = std::uint64_t{2} * 1024 * 1024 * 1024;
            std::uint64_t uncompressed{};
            for (mz_uint index{}; index < mz_zip_reader_get_num_files(&zip); ++index) {
                if (stop.stop_requested()) {
                    throw std::runtime_error{"server archive extraction interrupted"};
                }
                mz_zip_archive_file_stat entry{};
                if (!mz_zip_reader_file_stat(&zip, index, &entry) || entry.m_uncomp_size > limit - uncompressed) {
                    throw std::runtime_error{"invalid or oversized server ZIP archive"};
                }
                const auto mode = entry.m_external_attr >> 16;
                if (entry.m_is_directory || (mode & 0170000) == 0120000) {
                    continue;
                }
                uncompressed += entry.m_uncomp_size;
                const auto destination = archiveDestination(directory, entry.m_filename);
                std::ofstream output{destination, std::ios::binary};
                struct Extraction {
                    std::ofstream &output;
                    std::stop_token stop;
                } extraction{output, stop};
                const auto write = +[](void *opaque, mz_uint64, const void *data, std::size_t size) -> std::size_t {
                    auto &extraction = *static_cast<Extraction *>(opaque);
                    if (extraction.stop.stop_requested() ||
                        !extraction.output.write(static_cast<const char *>(data), static_cast<std::streamsize>(size))) {
                        return 0;
                    }
                    return size;
                };
                if (!output || !mz_zip_reader_extract_to_callback(&zip, index, write, &extraction, 0)) {
                    throw std::runtime_error{"could not extract server ZIP archive"};
                }
                output.close();
                if (!output) {
                    throw std::runtime_error{"could not write extracted file"};
                }
                setPermissions(destination, mode, name);
            }
        }

#ifdef __linux__
        std::size_t tarOctal(std::string_view field) {
            const auto start = field.find_first_not_of(' ');
            if (start == std::string_view::npos || field[start] == '\0') {
                return 0;
            }
            std::size_t value{};
            const auto parsed = std::from_chars(field.data() + start, field.data() + field.size(), value, 8);
            if (parsed.ec != std::errc{}) {
                throw std::runtime_error{"invalid TAR header"};
            }
            return value;
        }

        void extractTarXz(
            const std::filesystem::path &file,
            const std::filesystem::path &directory,
            const std::string &name,
            std::stop_token stop) {
            constexpr std::size_t limit{256 * 1024 * 1024};
            std::ifstream input{file, std::ios::binary};
            if (!input || std::filesystem::file_size(file) > limit) {
                throw std::runtime_error{"invalid or oversized XZ archive"};
            }
            const std::string compressed{std::istreambuf_iterator<char>{input}, {}};
            lzma_stream stream = LZMA_STREAM_INIT;
            const auto endStream = std::unique_ptr<lzma_stream, decltype(&lzma_end)>{&stream, lzma_end};
            if (lzma_stream_decoder(&stream, limit, LZMA_CONCATENATED) != LZMA_OK) {
                throw std::runtime_error{"could not initialize XZ decoder"};
            }
            stream.next_in = reinterpret_cast<const std::uint8_t *>(compressed.data());
            stream.avail_in = compressed.size();
            std::string tar;
            std::array<std::uint8_t, 65536> buffer{};
            auto status = LZMA_OK;
            while (status == LZMA_OK && !stop.stop_requested()) {
                stream.next_out = buffer.data();
                stream.avail_out = buffer.size();
                status = lzma_code(&stream, LZMA_FINISH);
                const auto size = buffer.size() - stream.avail_out;
                if (size > limit - tar.size()) {
                    throw std::runtime_error{"oversized server TAR archive"};
                }
                tar.append(reinterpret_cast<const char *>(buffer.data()), size);
            }
            if (status != LZMA_STREAM_END || stream.avail_in != 0) {
                throw std::runtime_error{"could not decode server XZ archive"};
            }

            constexpr std::size_t block{512};
            const std::string_view archive{tar};
            for (std::size_t offset{}; offset + block <= archive.size();) {
                if (stop.stop_requested()) {
                    throw std::runtime_error{"server archive extraction interrupted"};
                }
                const auto header = archive.substr(offset, block);
                if (header.front() == '\0') {
                    return;
                }
                const auto size = tarOctal(header.substr(124, 12));
                offset += block;
                if (size > archive.size() - offset) {
                    break;
                }
                if (header[156] == '0' || header[156] == '\0') {
                    const auto field = header.substr(0, 100);
                    const auto path = field.substr(0, field.find('\0'));
                    const auto destination = archiveDestination(directory, path);
                    std::ofstream output{destination, std::ios::binary};
                    output.write(archive.data() + offset, static_cast<std::streamsize>(size));
                    output.close();
                    if (!output) {
                        throw std::runtime_error{"could not write extracted file"};
                    }
                    setPermissions(destination, static_cast<unsigned>(tarOctal(header.substr(100, 8))), name);
                }
                offset += ((size + block - 1) / block) * block;
            }
            throw std::runtime_error{"truncated server TAR archive"};
        }
#endif

        void installArchive(
            const std::string &name,
            const std::filesystem::path &staging,
            const std::filesystem::path &content,
            std::stop_token stop) {
            std::string url;
            std::string expected;
            if (name == "dart") {
                if (DART_PLATFORM.empty()) {
                    throw std::runtime_error{"no Dart SDK available for this platform"};
                }
                url = std::format(
                    "https://storage.googleapis.com/dart-archive/channels/stable/release/"
                    "3.14.3/sdk/dartsdk-{}-release.zip",
                    DART_PLATFORM);
                const auto checksum = staging / "checksum";
                download(url + ".sha256", checksum, 1024, stop);
                std::ifstream input{checksum};
                input >> expected;
                if (expected.size() != 64 || expected.find_first_not_of("0123456789abcdef") != std::string::npos) {
                    throw std::runtime_error{"invalid Dart SDK checksum"};
                }
            } else {
                const auto package = std::ranges::find_if(PACKAGES, [&name](const auto &entry) {
                    return entry.name == name;
                });
                if (package == std::end(PACKAGES)) {
                    throw std::runtime_error{"no package available for this platform"};
                }
                url = "https://github.com/" + std::string{package->asset};
                expected = package->sha256;
            }
            const auto archive = staging / "package";
            if (download(url, archive, 512 * 1024 * 1024, stop) != expected) {
                throw std::runtime_error{"archive checksum mismatch"};
            }
#ifdef __linux__
            if (url.ends_with(".tar.xz")) {
                extractTarXz(archive, content, name, stop);
                return;
            }
#endif
            extractZip(archive, content, name, stop);
        }

        void run(
            const std::filesystem::path &program,
            const std::vector<std::string> &arguments,
            const std::filesystem::path &directory,
            std::stop_token stop) {
            std::ostringstream command;
            const auto append = [&command](const std::string &argument) {
#ifdef _WIN32
                command << '"' << argument << '"' << ' ';
#else
                command << std::quoted(argument) << ' ';
#endif
            };
            append(utf8(program));
            for (const auto &argument : arguments) {
                append(argument);
            }
            std::promise<int> result;
            auto exitCode = result.get_future();
            std::string errorLine;
            const ProcessRunner process{
                command.str(),
                directory,
                [&errorLine](const ProcessStreamType stream, const std::string &line) {
                    if (stream == ProcessStreamType::STDERR && !line.empty()) {
                        errorLine = line;
                    }
                },
                [&result](const int code) { result.set_value(code); }};
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::minutes{5};
            while (!stop.stop_requested() && std::chrono::steady_clock::now() < deadline) {
                if (exitCode.wait_for(std::chrono::milliseconds{100}) == std::future_status::ready) {
                    if (exitCode.get() != 0) {
                        throw std::runtime_error{errorLine.empty() ? "package manager failed" : errorLine};
                    }
                    return;
                }
            }
            throw std::runtime_error{"package installation interrupted or timed out"};
        }
    }

    std::vector<std::string> ServerInstaller::installedCommand(
        const std::string &name,
        const std::filesystem::path &node) {
        const auto cache = cacheDirectory();
        return cache.empty() ? std::vector<std::string>{} : commandIn(name, cache / name, node);
    }

    void ServerInstaller::install(
        const std::string &name,
        const std::filesystem::path &python,
        const std::filesystem::path &go,
        const std::filesystem::path &node,
        const std::filesystem::path &npm,
        std::stop_token stop) {
        if (stop.stop_requested() || !installedCommand(name, node).empty()) {
            return;
        }
        const auto cache = cacheDirectory();
        if (cache.empty()) {
            throw std::runtime_error{"user cache directory unavailable"};
        }
        std::filesystem::create_directories(cache);
        const auto destination = cache / name;
        const auto staging = cache / std::format("{}.install-{}", name, std::random_device{}());
        if (!std::filesystem::create_directory(staging)) {
            throw std::runtime_error{"could not create installation directory"};
        }
        try {
            const auto content = staging / "content";
            std::filesystem::create_directory(content);
            if (name == "pylsp") {
                if (python.empty()) {
                    throw std::runtime_error{"Python 3 with venv and pip is required"};
                }
                run(python, {"-m", "venv", "venv"}, content, stop);
#ifdef _WIN32
                const auto environmentPython = content / "venv" / "Scripts" / "python.exe";
#else
                const auto environmentPython = content / "venv" / "bin" / "python";
#endif
                run(environmentPython, {"-m", "pip", "install", "--no-input", "python-lsp-server"}, content, stop);
            } else if (name == "typescript-language-server") {
                if (node.empty() || npm.empty()) {
                    throw std::runtime_error{"Node.js and npm are required"};
                }
                const std::vector<std::string> arguments{
                    "install",
                    "--ignore-scripts",
                    "--no-audit",
                    "--no-fund",
                    "typescript-language-server",
                    "typescript"};
#ifdef _WIN32
                auto nodeArguments = std::vector{utf8(npm)};
                nodeArguments.insert(nodeArguments.end(), arguments.begin(), arguments.end());
                run(node, nodeArguments, content, stop);
#else
                run(npm, arguments, content, stop);
#endif
            } else if (name == "gopls") {
                if (go.empty()) {
                    throw std::runtime_error{"Go is required to install gopls"};
                }
                run(go, {"mod", "init", "etabli.local/gopls-install"}, staging, stop);
                run(go, {"get", "golang.org/x/tools/gopls@latest"}, staging, stop);
                run(go,
                    {"build", "-o", utf8(content / executableName(name)), "golang.org/x/tools/gopls"},
                    staging,
                    stop);
            } else {
                installArchive(name, staging, content, stop);
            }
            auto publish = content;
            if (commandIn(name, content, node).empty()) {
                for (const auto &entry : std::filesystem::directory_iterator{content}) {
                    if (entry.is_directory() && !commandIn(name, entry.path(), node).empty()) {
                        publish = entry.path();
                        break;
                    }
                }
            }
            if (stop.stop_requested() || commandIn(name, publish, node).empty()) {
                throw std::runtime_error{"installed executable unavailable"};
            }
            std::error_code error;
            std::filesystem::rename(publish, destination, error);
            if (error && installedCommand(name, node).empty()) {
                throw std::filesystem::filesystem_error{"could not publish installation", destination, error};
            }
        } catch (...) {
            std::error_code error;
            std::filesystem::remove_all(staging, error);
            throw;
        }
        std::error_code error;
        std::filesystem::remove_all(staging, error);
    }
}
