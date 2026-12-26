#pragma once
#include <vulkan/vulkan.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_vulkan.h>
#include <stdexcept>
#include "../Scene.h"

class Window {
    void process(const SDL_Event& e) {
        if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST)
            input = {};
        if (e.type != SDL_KEYDOWN && e.type != SDL_KEYUP) return;
        SDL_Scancode codes[] = {SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT,
            SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_SPACE,
            SDL_SCANCODE_C, SDL_SCANCODE_R, SDL_SCANCODE_ESCAPE};
        for (int i = 0; i < KeyCount; i++)
            if (e.key.keysym.scancode == codes[i] && !e.key.repeat)
                input.set(Key(i), e.type == SDL_KEYDOWN);
    }
public:
    InputDevice input;
    SDL_Window* handle;
    Window() {
        if (SDL_Init(SDL_INIT_VIDEO)) throw std::runtime_error(SDL_GetError());
        handle = SDL_CreateWindow("Lab 4 | Vulkan | Phong",SDL_WINDOWPOS_CENTERED,
            SDL_WINDOWPOS_CENTERED,Width,Height,SDL_WINDOW_VULKAN);
        if (!handle) throw std::runtime_error(SDL_GetError());
    }
    bool poll() {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) return false;
            process(e);
        }
        return !input.take(KeyEsc);
    }
    ~Window() {
        SDL_DestroyWindow(handle);
        SDL_Quit();
    }
};
