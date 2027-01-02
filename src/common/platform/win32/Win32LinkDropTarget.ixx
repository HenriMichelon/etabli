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
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <ole2.h>
#include <shlobj.h>
#include <windows.h>

export module etabli.platform.win32.link_drop_target;

import std;
import etabli.web_link;

export namespace etabli {
    class Win32LinkDropTarget final : public IDropTarget {
    public:
        Win32LinkDropTarget(
            HWND window,
            WebLinkDropHandler handler)
            : window{window},
              handler{std::move(handler)} {}

        HRESULT STDMETHODCALLTYPE QueryInterface(
            REFIID id,
            void **object) noexcept override {
            if (!object) {
                return E_POINTER;
            }
            *object = nullptr;
            if (IsEqualIID(id, IID_IUnknown) || IsEqualIID(id, IID_IDropTarget)) {
                *object = static_cast<IDropTarget *>(this);
                AddRef();
                return S_OK;
            }
            return E_NOINTERFACE;
        }

        ULONG STDMETHODCALLTYPE AddRef() noexcept override { return ++references; }

        ULONG STDMETHODCALLTYPE Release() noexcept override {
            const auto remaining = --references;
            if (remaining == 0) {
                delete this;
            }
            return remaining;
        }

        HRESULT STDMETHODCALLTYPE DragEnter(
            IDataObject *data,
            DWORD,
            POINTL point,
            DWORD *effect) noexcept override {
            try {
                link = getLink(data);
                return DragOver(0, point, effect);
            } catch (...) {
                link.reset();
                *effect = DROPEFFECT_NONE;
                return E_FAIL;
            }
        }

        HRESULT STDMETHODCALLTYPE DragOver(
            DWORD,
            POINTL point,
            DWORD *effect) noexcept override {
            try {
                const auto allowed = std::exchange(*effect, DROPEFFECT_NONE);
                if (link && dispatch(nullptr, point)) {
                    *effect = linkEffect(allowed);
                }
                return S_OK;
            } catch (...) {
                return E_FAIL;
            }
        }

        HRESULT STDMETHODCALLTYPE DragLeave() noexcept override {
            link.reset();
            return S_OK;
        }

        HRESULT STDMETHODCALLTYPE Drop(
            IDataObject *,
            DWORD,
            POINTL point,
            DWORD *effect) noexcept override {
            try {
                const auto selected = linkEffect(std::exchange(*effect, DROPEFFECT_NONE));
                auto dropped = std::exchange(link, std::nullopt);
                if (selected != DROPEFFECT_NONE && dropped && dispatch(&*dropped, point)) {
                    *effect = selected;
                }
                return S_OK;
            } catch (...) {
                return E_FAIL;
            }
        }

    private:
        HWND window;
        WebLinkDropHandler handler;
        std::optional<WebLink> link;
        std::atomic<ULONG> references{1};

        bool dispatch(
            const WebLink *value,
            POINTL screen) const {
            POINT client{screen.x, screen.y};
            return ScreenToClient(window, &client) && handler(value, client.x, client.y);
        }

        static DWORD linkEffect(DWORD allowed) noexcept {
            if ((allowed & DROPEFFECT_LINK) != 0) {
                return DROPEFFECT_LINK;
            }
            return allowed & DROPEFFECT_COPY;
        }

        static std::string utf8(std::wstring_view text) {
            if (text.empty()) {
                return {};
            }
            const auto length = static_cast<int>(text.size());
            const auto size = WideCharToMultiByte(
                CP_UTF8,
                WC_ERR_INVALID_CHARS,
                text.data(),
                length,
                nullptr,
                0,
                nullptr,
                nullptr);
            if (size <= 0) {
                return {};
            }
            std::string result(static_cast<std::size_t>(size), '\0');
            if (WideCharToMultiByte(
                    CP_UTF8,
                    WC_ERR_INVALID_CHARS,
                    text.data(),
                    length,
                    result.data(),
                    size,
                    nullptr,
                    nullptr) == 0) {
                return {};
            }
            return result;
        }

        static void readData(
            IDataObject *data,
            CLIPFORMAT format,
            const std::function<void(std::span<const char>)> &read) {
            if (!data || !format) {
                return;
            }
            FORMATETC request{format, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
            STGMEDIUM medium{};
            if (FAILED(data->GetData(&request, &medium))) {
                return;
            }
            const auto release = [](STGMEDIUM *value) { ReleaseStgMedium(value); };
            const std::unique_ptr<STGMEDIUM, decltype(release)> storage{&medium, release};
            if (medium.tymed != TYMED_HGLOBAL) {
                return;
            }
            const auto handle = medium.hGlobal;
            const auto unlock = [handle](const char *) { GlobalUnlock(handle); };
            const std::unique_ptr<const char, decltype(unlock)> bytes{
                static_cast<const char *>(GlobalLock(handle)),
                unlock};
            const auto size = GlobalSize(handle);
            if (bytes && size <= 1024 * 1024) {
                read({bytes.get(), size});
            }
        }

        static std::optional<WebLink> getLink(IDataObject *data) {
            const auto format = [](const wchar_t *name) {
                return static_cast<CLIPFORMAT>(RegisterClipboardFormatW(name));
            };
            std::optional<WebLink> result;
            readData(data, format(L"text/x-moz-url"), [&](std::span<const char> bytes) {
                result = parseMozillaWebLink({bytes.data(), bytes.size()});
            });
            if (!result) {
                readData(data, format(L"UniformResourceLocatorW"), [&](std::span<const char> bytes) {
                    result = parseMozillaWebLink({bytes.data(), bytes.size()});
                });
            }
            if (!result) {
                readData(data, format(L"UniformResourceLocator"), [&](std::span<const char> bytes) {
                    const std::string_view text{bytes.data(), bytes.size()};
                    result = parseWebLink(text.substr(0, text.find('\0')));
                });
            }
            if (result && result->title.empty()) {
                readData(data, format(L"FileGroupDescriptorW"), [&](std::span<const char> bytes) {
                    if (bytes.size() < sizeof(FILEGROUPDESCRIPTORW)) {
                        return;
                    }
                    FILEGROUPDESCRIPTORW group{};
                    std::memcpy(&group, bytes.data(), sizeof(group));
                    if (group.cItems == 1) {
                        const auto &name = group.fgd[0].cFileName;
                        const std::wstring_view filename{name, std::ranges::find(name, L'\0')};
                        if (filename.ends_with(L".url")) {
                            result->title = utf8(filename.substr(0, filename.size() - 4));
                        }
                    }
                });
            }
            return result;
        }
    };
}
