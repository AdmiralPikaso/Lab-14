#include "Renderer.h"

#include <windowsx.h>

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <memory>
#include <sstream>
#include <string_view>
#include <vector>

namespace
{
constexpr int previewWidth = 1120;
constexpr int previewHeight = 700;
constexpr GLenum bgr = 0x80E0;

std::filesystem::path executableDirectory()
{
    std::wstring name(32768, L'\0');
    const DWORD length = GetModuleFileNameW(nullptr, name.data(), static_cast<DWORD>(name.size()));
    if (length == 0 || length == name.size())
        throw std::runtime_error("Cannot determine the executable path.");
    name.resize(length);
    return std::filesystem::path(name).parent_path();
}

std::wstring utf16(const char* text)
{
    const int size = MultiByteToWideChar(CP_UTF8, 0, text, -1, nullptr, 0);
    if (!size)
        return L"Unknown error";
    std::wstring wide(size, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text, -1, wide.data(), size);
    wide.pop_back();
    return wide;
}

class GraphicsContext
{
public:
    GraphicsContext() = default;
    GraphicsContext(const GraphicsContext&) = delete;
    GraphicsContext& operator=(const GraphicsContext&) = delete;

    ~GraphicsContext()
    {
        wglMakeCurrent(nullptr, nullptr);
        if (core_)
            wglDeleteContext(core_);
        if (dc_)
            ReleaseDC(window_, dc_);
    }

    void open(HWND window)
    {
        window_ = window;
        dc_ = GetDC(window_);
        if (!dc_)
            throw std::runtime_error("Cannot get the window device context.");

        PIXELFORMATDESCRIPTOR descriptor{};
        descriptor.nSize = sizeof(descriptor);
        descriptor.nVersion = 1;
        descriptor.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
        descriptor.iPixelType = PFD_TYPE_RGBA;
        descriptor.cColorBits = 32;
        descriptor.cDepthBits = 24;
        const int chosen = ChoosePixelFormat(dc_, &descriptor);
        if (!chosen || !SetPixelFormat(dc_, chosen, &descriptor))
            throw std::runtime_error("Cannot set the OpenGL pixel format.");

        // WGL requires a temporary context to look up the modern context creation function.
        const HGLRC bootstrap = wglCreateContext(dc_);
        if (!bootstrap)
            throw std::runtime_error("Cannot create the temporary WGL context.");
        try
        {
            if (!wglMakeCurrent(dc_, bootstrap))
                throw std::runtime_error("Cannot activate the temporary WGL context.");
            using CreateContext = HGLRC (WINAPI*)(HDC, HGLRC, const int*);
            const auto create = lab14::loadGl<CreateContext>("wglCreateContextAttribsARB");
            constexpr int majorVersion = 0x2091, minorVersion = 0x2092;
            constexpr int profileMask = 0x9126, coreProfile = 0x0001;
            const int attributes[]{majorVersion, 3, minorVersion, 3, profileMask, coreProfile, 0};
            core_ = create(dc_, nullptr, attributes);
            if (!core_ || !wglMakeCurrent(dc_, core_))
                throw std::runtime_error("An OpenGL 3.3 Core graphics driver is required.");
        }
        catch (...)
        {
            wglMakeCurrent(nullptr, nullptr);
            wglDeleteContext(bootstrap);
            throw;
        }
        wglDeleteContext(bootstrap);
    }

    void present() const { SwapBuffers(dc_); }

private:
    HWND window_ = nullptr;
    HDC dc_ = nullptr;
    HGLRC core_ = nullptr;
};

class Window
{
public:
    ~Window()
    {
        if (handle)
            DestroyWindow(handle);
    }

    Window() = default;
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;
    HWND handle = nullptr;
};

class SceneApp
{
public:
    int run(HINSTANCE instance, int showCommand, bool smoke, const std::filesystem::path& directory)
    {
        WNDCLASSW type{};
        type.style = CS_OWNDC;
        type.lpfnWndProc = dispatch;
        type.hInstance = instance;
        type.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        type.lpszClassName = L"Lab14Lighting";
        if (!RegisterClassW(&type))
            throw std::runtime_error("Cannot register the application window.");

        RECT size{0, 0, previewWidth, previewHeight};
        AdjustWindowRect(&size, WS_OVERLAPPEDWINDOW, FALSE);
        window_.handle = CreateWindowExW(0, type.lpszClassName, L"Lab 14", WS_OVERLAPPEDWINDOW,
                                         CW_USEDEFAULT, CW_USEDEFAULT, size.right - size.left,
                                         size.bottom - size.top, nullptr, nullptr, instance, this);
        if (!window_.handle)
            throw std::runtime_error("Cannot create the application window.");
        context_.open(window_.handle);
        renderer_ = std::make_unique<lab14::Renderer>();
        renderer_->load(directory);
        if (smoke)
        {
            verifyRendering(directory);
            return 0;
        }

        updateTitle();
        ShowWindow(window_.handle, showCommand);
        UpdateWindow(window_.handle);
        MSG message{};
        BOOL result;
        while ((result = GetMessageW(&message, nullptr, 0, 0)) > 0)
        {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        return result < 0 ? 1 : static_cast<int>(message.wParam);
    }

private:
    static LRESULT CALLBACK dispatch(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
    {
        if (message == WM_NCCREATE)
        {
            const auto create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
            SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
        }
        const auto app = reinterpret_cast<SceneApp*>(GetWindowLongPtrW(window, GWLP_USERDATA));
        return app ? app->handleMessage(window, message, wParam, lParam)
                   : DefWindowProcW(window, message, wParam, lParam);
    }

    LRESULT handleMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
    {
        switch (message)
        {
        case WM_CLOSE:
            PostQuitMessage(0);
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_SIZE:
            InvalidateRect(window, nullptr, FALSE);
            return 0;
        case WM_PAINT:
        {
            PAINTSTRUCT paint{};
            BeginPaint(window, &paint);
            if (renderer_)
            {
                RECT rectangle{};
                GetClientRect(window, &rectangle);
                renderer_->draw(rectangle.right, rectangle.bottom, camera_, sun_, point_, spot_);
                context_.present();
            }
            EndPaint(window, &paint);
            return 0;
        }
        case WM_KEYDOWN:
            if (key(wParam, (lParam & (1L << 30)) != 0))
                return 0;
            break;
        case WM_LBUTTONDOWN:
            previousMouse_ = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            SetCapture(window);
            return 0;
        case WM_LBUTTONUP:
            if (GetCapture() == window)
                ReleaseCapture();
            return 0;
        case WM_MOUSEMOVE:
            if (GetCapture() == window && (wParam & MK_LBUTTON))
            {
                const POINT current{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
                camera_.yaw = std::remainder(camera_.yaw + (previousMouse_.x - current.x) * 0.30f, 360.0f);
                camera_.pitch = std::clamp(camera_.pitch + (current.y - previousMouse_.y) * 0.25f, 8.0f, 78.0f);
                previousMouse_ = current;
                InvalidateRect(window, nullptr, FALSE);
            }
            return 0;
        case WM_MOUSEWHEEL:
        {
            const float ticks = static_cast<float>(GET_WHEEL_DELTA_WPARAM(wParam)) / WHEEL_DELTA;
            camera_.distance = std::clamp(camera_.distance * std::pow(0.90f, ticks), 5.2f, 22.0f);
            InvalidateRect(window, nullptr, FALSE);
            return 0;
        }
        }
        return DefWindowProcW(window, message, wParam, lParam);
    }

    bool key(WPARAM code, bool repeated)
    {
        const bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        const bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        if (shift && !ctrl)
        {
            if (code == VK_UP)
                code = VK_ADD;
            else if (code == VK_DOWN)
                code = VK_SUBTRACT;
        }

        switch (code)
        {
        case VK_LEFT:
            if (ctrl)
                spot_.yaw = std::remainder(spot_.yaw - 5.0f, 360.0f);
            else
                sun_.yaw = std::remainder(sun_.yaw - 5.0f, 360.0f);
            break;
        case VK_RIGHT:
            if (ctrl)
                spot_.yaw = std::remainder(spot_.yaw + 5.0f, 360.0f);
            else
                sun_.yaw = std::remainder(sun_.yaw + 5.0f, 360.0f);
            break;
        case VK_UP:
            if (ctrl)
                spot_.pitch = std::min(spot_.pitch + 5.0f, 85.0f);
            else
                sun_.pitch = std::min(sun_.pitch + 5.0f, 89.0f);
            break;
        case VK_DOWN:
            if (ctrl)
                spot_.pitch = std::max(spot_.pitch - 5.0f, -85.0f);
            else
                sun_.pitch = std::max(sun_.pitch - 5.0f, -15.0f);
            break;
        case VK_PRIOR:
            if (ctrl)
                spot_.intensity = std::min(spot_.intensity + 0.1f, 2.0f);
            else
                sun_.intensity = std::min(sun_.intensity + 0.1f, 2.0f);
            break;
        case VK_NEXT:
            if (ctrl)
                spot_.intensity = std::max(spot_.intensity - 0.1f, 0.0f);
            else
                sun_.intensity = std::max(sun_.intensity - 0.1f, 0.0f);
            break;
        case 'L':
            if (!repeated)
                sun_.enabled = !sun_.enabled;
            break;
        case 'A':
            if (ctrl)
                spot_.position[0] -= 0.1f;
            else
                point_.position[0] -= 0.1f;
            break;
        case 'D':
            if (ctrl)
                spot_.position[0] += 0.1f;
            else
                point_.position[0] += 0.1f;
            break;
        case 'Q':
            if (ctrl)
                spot_.position[1] -= 0.1f;
            else
                point_.position[1] -= 0.1f;
            break;
        case 'E':
            if (ctrl)
                spot_.position[1] += 0.1f;
            else
                point_.position[1] += 0.1f;
            break;
        case 'W':
            if (ctrl)
                spot_.position[2] -= 0.1f;
            else
                point_.position[2] -= 0.1f;
            break;
        case 'S':
            if (ctrl)
                spot_.position[2] += 0.1f;
            else
                point_.position[2] += 0.1f;
            break;
        case VK_OEM_PLUS:
        case VK_ADD:
            if (ctrl)
                spot_.intensity = std::min(spot_.intensity + 0.1f, 2.0f);
            else
                point_.intensity = std::min(point_.intensity + 0.1f, 2.0f);
            break;
        case VK_OEM_MINUS:
        case VK_SUBTRACT:
            if (ctrl)
                spot_.intensity = std::max(spot_.intensity - 0.1f, 0.0f);
            else
                point_.intensity = std::max(point_.intensity - 0.1f, 0.0f);
            break;
        case VK_OEM_4: // [
            if (!ctrl)
                return false;
            spot_.coneAngle = std::max(spot_.coneAngle - 2.0f, 8.0f);
            break;
        case VK_OEM_6: // ]
            if (!ctrl)
                return false;
            spot_.coneAngle = std::min(spot_.coneAngle + 2.0f, 90.0f);
            break;
        case 'P':
            if (!repeated)
                point_.enabled = !point_.enabled;
            break;
        case 'O':
            if (!ctrl && !repeated)
                spot_.enabled = !spot_.enabled;
            break;
        case '0':
        case VK_NUMPAD0:
            sun_ = {};
            point_ = {};
            spot_ = {};
            camera_ = {};
            break;
        case VK_ESCAPE:
            PostQuitMessage(0);
            return true;
        default:
            return false;
        }
        updateTitle();
        InvalidateRect(window_.handle, nullptr, FALSE);
        return true;
    }

    void updateTitle() const
    {
        std::wostringstream title;
        title << L"Лаб. 14 — Полевая станция | Солнце ";
        if (sun_.enabled)
            title << std::lround(sun_.intensity * 100.0f) << L"% · "
                  << std::lround(sun_.yaw) << L"° / " << std::lround(sun_.pitch) << L"°";
        else
            title << L"выкл.";
        title << L" | Точечный ";
        if (point_.enabled)
            title << std::lround(point_.intensity * 100.0f) << L"% · " << std::fixed << std::setprecision(1)
                  << L"(" << point_.position[0] << L", " << point_.position[1] << L", " << point_.position[2] << L")";
        else
            title << L"выкл.";
        title << L" | Прожектор ";
        if (spot_.enabled)
            title << std::lround(spot_.intensity * 100.0f) << L"% · " << std::lround(spot_.coneAngle) << L"° · "
                  << std::lround(spot_.yaw) << L"° / " << std::lround(spot_.pitch) << L"° · (" << std::fixed
                  << std::setprecision(1) << spot_.position[0] << L", " << spot_.position[1] << L", "
                  << spot_.position[2] << L")";
        else
            title << L"выкл.";
        title << L" | L/P/O · Ctrl — прожектор · 0";
        SetWindowTextW(window_.handle, title.str().c_str());
    }

    std::vector<unsigned char> capture(const lab14::DirectionalLight& light, const lab14::PointLight& point,
                                       const lab14::Spotlight& spot) const
    {
        renderer_->draw(previewWidth, previewHeight, camera_, light, point, spot);
        std::vector<unsigned char> pixels(previewWidth * previewHeight * 3);
        glReadPixels(0, 0, previewWidth, previewHeight, bgr, GL_UNSIGNED_BYTE, pixels.data());
        if (glGetError() != GL_NO_ERROR)
            throw std::runtime_error("OpenGL could not render or read back the scene.");
        return pixels;
    }

    static void savePreview(const std::filesystem::path& path, const std::vector<unsigned char>& pixels)
    {
        BITMAPFILEHEADER file{};
        file.bfType = 0x4D42;
        file.bfOffBits = sizeof(file) + sizeof(BITMAPINFOHEADER);
        file.bfSize = file.bfOffBits + static_cast<DWORD>(pixels.size());
        BITMAPINFOHEADER info{};
        info.biSize = sizeof(info);
        info.biWidth = previewWidth;
        info.biHeight = previewHeight;
        info.biPlanes = 1;
        info.biBitCount = 24;
        info.biSizeImage = static_cast<DWORD>(pixels.size());

        std::ofstream output(path, std::ios::binary);
        output.exceptions(std::ios::failbit | std::ios::badbit);
        output.write(reinterpret_cast<const char*>(&file), sizeof(file));
        output.write(reinterpret_cast<const char*>(&info), sizeof(info));
        output.write(reinterpret_cast<const char*>(pixels.data()), static_cast<std::streamsize>(pixels.size()));
        output.close();
    }

    void verifyRendering(const std::filesystem::path& directory) const
    {
        const auto baseline = capture(sun_, point_, spot_);
        auto changed = sun_;
        changed.enabled = false;
        const auto unlit = capture(changed, point_, spot_);
        changed = sun_;
        changed.intensity = 0.48f;
        const auto dimmed = capture(changed, point_, spot_);
        changed = sun_;
        changed.yaw = 105.0f;
        changed.pitch = 22.0f;
        const auto rotated = capture(changed, point_, spot_);

        const auto difference = [&baseline](const auto& other)
        {
            std::size_t changedPixels = 0;
            for (std::size_t i = 0; i < baseline.size(); i += 3)
                if (std::abs(baseline[i] - other[i]) + std::abs(baseline[i + 1] - other[i + 1]) +
                    std::abs(baseline[i + 2] - other[i + 2]) > 12)
                    ++changedPixels;
            return changedPixels;
        };
        const auto switchDifference = difference(unlit);
        const auto intensityDifference = difference(dimmed);
        const auto directionDifference = difference(rotated);
        if (std::min({switchDifference, intensityDifference, directionDifference}) < 2000)
            throw std::runtime_error("The scene did not respond to directional light changes.");

        auto point = point_;
        point.enabled = false;
        const auto pointSwitch = difference(capture(sun_, point, spot_));
        point = point_;
        point.intensity = 0.4f;
        const auto pointIntensity = difference(capture(sun_, point, spot_));
        point = point_;
        point.position = {-1.5f, 1.4f, 0.8f};
        const auto pointPosition = difference(capture(sun_, point, spot_));
        if (std::min({pointSwitch, pointIntensity, pointPosition}) < 2000)
            throw std::runtime_error("The scene did not respond to point light changes.");

        auto spot = spot_;
        spot.enabled = false;
        const auto spotSwitch = difference(capture(sun_, point_, spot));
        spot = spot_;
        spot.intensity = 0.4f;
        const auto spotIntensity = difference(capture(sun_, point_, spot));
        spot = spot_;
        spot.position = {-2.3f, 3.0f, 2.2f};
        const auto spotPosition = difference(capture(sun_, point_, spot));
        spot = spot_;
        spot.yaw += 15.0f;
        spot.pitch -= 8.0f;
        const auto spotDirection = difference(capture(sun_, point_, spot));
        spot = spot_;
        spot.coneAngle = 16.0f;
        const auto spotCone = difference(capture(sun_, point_, spot));
        if (std::min({spotSwitch, spotIntensity, spotPosition, spotDirection, spotCone}) < 800)
            throw std::runtime_error("The scene did not respond to spotlight changes.");

        savePreview(directory / "Lab14-preview.bmp", baseline);
        std::ofstream report(directory / "Lab14-smoke.txt");
        report.exceptions(std::ios::failbit | std::ios::badbit);
        report << "OpenGL: " << reinterpret_cast<const char*>(glGetString(GL_VERSION))
               << "\nRenderer: " << reinterpret_cast<const char*>(glGetString(GL_RENDERER))
               << "\nChanged pixels when toggled: " << switchDifference
               << "\nChanged pixels when dimmed: " << intensityDifference
               << "\nChanged pixels when rotated: " << directionDifference
               << "\nChanged pixels with point light off: " << pointSwitch
               << "\nChanged pixels with point light dimmed: " << pointIntensity
               << "\nChanged pixels with point light moved: " << pointPosition
               << "\nChanged pixels with spotlight off: " << spotSwitch
               << "\nChanged pixels with spotlight dimmed: " << spotIntensity
               << "\nChanged pixels with spotlight moved: " << spotPosition
               << "\nChanged pixels with spotlight rotated: " << spotDirection
               << "\nChanged pixels with spotlight cone narrowed: " << spotCone << '\n';
        report.close();
    }

    Window window_;
    GraphicsContext context_;
    std::unique_ptr<lab14::Renderer> renderer_;
    lab14::Camera camera_;
    lab14::DirectionalLight sun_;
    lab14::PointLight point_;
    lab14::Spotlight spot_;
    POINT previousMouse_{};
};
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR command, int showCommand)
{
    SetProcessDPIAware();
    std::wstring_view arguments(command);
    while (!arguments.empty() && (arguments.front() == L' ' || arguments.front() == L'\t'))
        arguments.remove_prefix(1);
    while (!arguments.empty() && (arguments.back() == L' ' || arguments.back() == L'\t' ||
                                  arguments.back() == L'\r' || arguments.back() == L'\n'))
        arguments.remove_suffix(1);
    const bool smoke = arguments == L"--smoke";
    std::filesystem::path directory;
    try
    {
        directory = executableDirectory();
        SceneApp app;
        return app.run(instance, showCommand, smoke, directory);
    }
    catch (const std::exception& error)
    {
        if (smoke && !directory.empty())
            std::ofstream(directory / "Lab14-smoke.txt") << error.what() << '\n';
        else
            MessageBoxW(nullptr, utf16(error.what()).c_str(), L"Лаб. 14 — ошибка", MB_OK | MB_ICONERROR);
        return 1;
    }
}
