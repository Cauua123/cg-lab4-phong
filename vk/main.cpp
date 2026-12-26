#include "Renderer.h"
#include <iostream>

int main(int argc, char** argv) {
    try {
        Window window;
        Renderer renderer(window.handle);
        Timer timer;
        Scene scene;
        bool test = argc > 1 && std::string(argv[1]) == "--test";
        int frames = 0;
        while (window.poll()) {
            if (SDL_GetWindowFlags(window.handle) & SDL_WINDOW_MINIMIZED) {
                SDL_Delay(40);
                timer.tick();
                continue;
            }
            scene.update(window.input,timer.tick());
            renderer.draw(scene);
            if (test && ++frames == 12) return 0;
            if (test && frames == 6) window.input.set(Clear,true);
            if (test && frames == 7 && !scene.clearOnly) return 2;
        }
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
