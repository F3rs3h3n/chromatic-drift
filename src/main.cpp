#include "ofMain.h"
#include "ofApp.h"
#include "ofAppGLFWWindow.h"
#include <iostream>
#include <windows.h>

namespace {
BOOL WINAPI consoleEvent(DWORD event) {
    if (event != CTRL_C_EVENT && event != CTRL_BREAK_EVENT) return FALSE;
    ofApp::cancelRequested = true;
    return TRUE;
}
}

int wmain(int argc, wchar_t* argv[]) {
    ExportSettings options;
    const bool batch = argc > 1 && std::wstring(argv[1]) == L"--export";
    if (batch) {
        try {
            if (std::wstring(argv[argc - 1]) == L"--cpu") {
                --argc;
                options.cpu = true;
            }
            if (argc != 4 && argc != 7) throw std::invalid_argument("arguments");
            options.input = std::filesystem::absolute(argv[2]);
            options.output = std::filesystem::absolute(argv[3]);
            if (argc == 7) {
                options.width = std::stoi(argv[4]);
                options.height = std::stoi(argv[5]);
                options.fps = std::stoi(argv[6]);
            }
        } catch (const std::exception&) {
            std::cerr << "Usage: mySketch --export input.wav output.mp4 [width height fps] [--cpu]\n";
            return 2;
        }
        SetConsoleCtrlHandler(consoleEvent, TRUE);
    }

    ofGLFWWindowSettings window;
    window.setSize(batch ? 320 : 1024, batch ? 180 : 768);
    window.visible = !batch;
    window.windowMode = OF_WINDOW;
#if defined(OF_GL_VERSION_MAJOR) && defined(OF_GL_VERSION_MINOR)
    window.setGLVersion(OF_GL_VERSION_MAJOR, OF_GL_VERSION_MINOR);
#endif
    auto context = ofCreateWindow(window);
    ofRunApp(context, std::make_shared<ofApp>(options));
    return ofRunMainLoop();
}
