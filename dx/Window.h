#pragma once
#define NOMINMAX
#include <windows.h>
#include <stdexcept>
#include "../Scene.h"

class Window {
    static LRESULT CALLBACK procedure(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
        // При создании окна сохраняем адрес экземпляра для следующих сообщений.
        if (msg == WM_NCCREATE) {
            auto info = reinterpret_cast<CREATESTRUCT*>(l);
            SetWindowLongPtr(hwnd, GWLP_USERDATA, (LONG_PTR)info->lpCreateParams);
        }
        auto self = reinterpret_cast<Window*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
        if (msg == WM_DESTROY) {
            PostQuitMessage(0);
            return 0;
        }
        if (self && msg == WM_KILLFOCUS) self->input = {};
        if (self && (msg == WM_KEYDOWN || msg == WM_KEYUP)) {
            int codes[] = {VK_LEFT,VK_RIGHT,VK_UP,VK_DOWN,VK_SPACE,'C','R',VK_ESCAPE};
            for (int i = 0; i < KeyCount; ++i)
                if (w == codes[i]) self->input.set(Key(i), msg == WM_KEYDOWN);
            return 0;
        }
        return DefWindowProc(hwnd, msg, w, l);
    }
public:
    HWND handle;
    InputDevice input;
    Window() {
        WNDCLASS wc{};
        wc.lpfnWndProc = procedure;
        wc.hInstance = GetModuleHandle(nullptr);
        wc.lpszClassName = L"Lab4";
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        if (!RegisterClass(&wc)) throw std::runtime_error("RegisterClass");
        DWORD style = WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
        RECT rect{0,0,Width,Height};
        AdjustWindowRect(&rect, style, FALSE);
        handle = CreateWindow(wc.lpszClassName, L"Lab 4 | DirectX 12 | Phong",
            style, CW_USEDEFAULT, CW_USEDEFAULT, rect.right-rect.left,
            rect.bottom-rect.top, nullptr, nullptr, wc.hInstance, this);
        if (!handle) throw std::runtime_error("CreateWindow");
        ShowWindow(handle, SW_SHOW);
    }
    bool poll() {
        MSG msg{};
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) return false;
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        return !input.take(KeyEsc);
    }
    ~Window() { if (IsWindow(handle)) DestroyWindow(handle); }
};
