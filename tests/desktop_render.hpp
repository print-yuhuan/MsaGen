#pragma once
// Draw to a hidden native window. Sample the actual blue underline, including
// the transform applied by the renderer after layout has reached its target.
void renderedMotion() {
    require(glfwInit() != 0, "GLFW initialization");
    struct Shutdown {
        ~Shutdown() { glfwTerminate(); }
    } shutdown;
    core::window::WindowCreateRequest request;
    request.visible = request.resizable = request.decorated = false;
    request.highDpi = true;
    request.title = "MsaGen renderer check";
    request.width = 1280;
    request.height = 820;
    request.renderApi = core::render::windowRenderApi();
    auto *window = static_cast<GLFWwindow *>(core::window::createWindow(request));
    require(window && !glfwGetWindowAttrib(window, GLFW_VISIBLE), "hidden OpenGL window");
    auto backend = core::render::createRenderBackend(window, nullptr, false);
    require(backend && backend->initialize(), "OpenGL 3.3 is required");
    backend->makeCurrent();
    core::render::ScopedRenderBackend current(*backend);
    glfwSwapInterval(0);
    core::TextPrimitive::setDefaultFontFiles(gui::font(), gui::font());
    core::dsl::Runtime runtime;
    require(runtime.initialize(window), "desktop runtime");
    state.motion = true;
    int width = 0, height = 0;
    glfwGetFramebufferSize(window, &width, &height);
    require(width >= 1024 && height >= 620, "framebuffer size");
    std::vector<unsigned char> pixels(width * 4);
    for (float scale : {1.f, 1.25f, 1.5f, 2.f}) {
        Ui *live = nullptr;
        const auto framePosition = [&](Page page) {
            state.navigate(page);
            runtime.compose("desktop", width / scale, height / scale, [&](Ui &u, eui::Screen screen) {
                live = &u;
                screen.pixelScale = scale;
                gui::compose(u, screen);
            });
            runtime.update(window, 1.f/60, 1.f/scale, scale, false);
            runtime.requestFullPaint();
            backend->beginFrame({window, core::window::nativeWindowInfo(window), width, height, scale});
            runtime.render(width, height, scale, eui::Color(gui::bg));
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glReadBuffer(GL_BACK);
            const auto &nav = live->find("pages")->frame;
            const int lineY = int((nav.y + nav.height - 1.f) * scale);
            glReadPixels(0, height - lineY - 1, width, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            require(glGetError() == GL_NO_ERROR, "GPU readback");
            ++frames;
            int count = 0;
            double center = 0;
            for (int x = int(nav.x*scale); x < int((nav.x+nav.width)*scale) && x < width; ++x) {
                const auto *rgb = &pixels[4*x];
                if (rgb[2] - rgb[0] > 100) {
                    center += x + .5;
                    ++count;
                }
            }
            require(std::abs(count / scale - 24) < 3, "stable navigation indicator width");
            return center / count / scale;
        };
        for (int i=0; i<12; ++i) framePosition(Page::Data);
        const double left = framePosition(Page::Data);
        const double target = left + live->find("pages")->frame.width * 5 / 6;
        const double first = framePosition(Page::About);
        const double second = framePosition(Page::About);
        const double reversed = framePosition(Page::Data);
        require(first > left && second > first && second < target &&
                reversed < second && reversed > left, "visible in-flight reversal");
        double last = reversed;
        for (int i=0; i<12; ++i) {
            const double x = framePosition(Page::About);
            require(x >= last - 1 && x <= target + 1, "no backwards jump or overshoot");
            last = x;
        }
        require(std::abs(last - target) <= 1, "indicator lands on the selected tab");
        const auto icon = platform::icons::detail::lookup(msa::app_icon_svg, 32, scale);
        require(icon && icon->descriptor().width == int(32 * scale), "device-resolution icon");
    }
    require(!glfwGetWindowAttrib(window, GLFW_VISIBLE), "no visible test windows");
    platform::icons::clear();
    runtime.shutdown();
}
