/**
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#include "SamplesGame.h"

namespace {
    LOG_DECLARE_MODULE(SamplesGame);
}

using std::pair;
using std::string;

// Declare our game instance
SamplesGame game;

//----------------------------------------------------------------------------
void
SamplesGame::initialize() noexcept {
    _font = required(Font::create("res/ui/arial.gpb"), "its font");

    for (auto& sampleList : samples()) {
        std::sort(sampleList.begin(), sampleList.end());
    }

    // Create the selection form
    _sampleSelectForm = Form::create("sampleSelect", nullptr, Layout::LAYOUT_VERTICAL);
    _sampleSelectForm->setWidth(220);
    _sampleSelectForm->setHeight(1, true);
    _sampleSelectForm->setScroll(Container::SCROLL_VERTICAL);
    const size_t size = samples().size();

    for (size_t i = 0; i < size; ++i) {
        auto categoryLabel = Label::create(categories()[i]);
        categoryLabel->setFontSize(22);
        categoryLabel->setText(categories()[i]);
        _sampleSelectForm->addControl(categoryLabel);

        const SampleRecordList& list = samples()[i];
        for (const auto& sampleRecord : list) {
            auto sampleButton = Button::create(sampleRecord.title);
            sampleButton->setText(sampleRecord.title);
            sampleButton->setWidth(1, true);
            sampleButton->setHeight(50);
            _connections.push_back(listen<Control::Event::Click>(*sampleButton, *this));
            _sampleSelectForm->addControl(sampleButton);
        }
    }

    _sampleSelectForm->setFocus();

    // Disable virtual gamepads.
    unsigned int gamepadCount = getGamepadCount();

    for (size_t i = 0; i < gamepadCount; i++) {
        Gamepad* gamepad = getGamepad(i, false);
        if (gamepad->isVirtual()) {
            VirtualGamepad::getForm(gamepad)->setEnabled(false);
        }
    }

    handleArguments();
}

//----------------------------------------------------------------------------
/**
 * Saves the frame being drawn (the back buffer) as a 24-bit BMP file.
 * The screenshot's rows are bottom-up, which is also the order BMP stores them in.
 */
static void
saveScreenshot(const std::string& path) {
    const std::shared_ptr<Image> screenshot = FrameBuffer::createScreenshot(Image::RGBA);
    const unsigned int width = screenshot->getWidth();
    const unsigned int height = screenshot->getHeight();
    const unsigned char* rgba = screenshot->getData();

    const unsigned int rowSize = (width * 3 + 3) & ~3u;  // BMP rows are padded to 4 bytes
    const unsigned int imageSize = rowSize * height;
    const unsigned int fileHeaderSize = 14;
    const unsigned int infoHeaderSize = 40;

    std::vector<unsigned char> file(fileHeaderSize + infoHeaderSize + imageSize, 0);
    auto put16 = [&file](size_t at, unsigned int value) {
        file[at] = value & 0xFF;
        file[at + 1] = (value >> 8) & 0xFF;
    };
    auto put32 = [&file](size_t at, unsigned int value) {
        for (int i = 0; i < 4; ++i)
            file[at + i] = (value >> (8 * i)) & 0xFF;
    };
    file[0] = 'B';
    file[1] = 'M';
    put32(2, static_cast<unsigned int>(file.size()));
    put32(10, fileHeaderSize + infoHeaderSize);  // offset of the pixels
    put32(14, infoHeaderSize);
    put32(18, width);
    put32(22, height);  // positive: rows are stored bottom-up
    put16(26, 1);       // planes
    put16(28, 24);      // bits per pixel
    put32(34, imageSize);

    for (unsigned int y = 0; y < height; ++y) {
        unsigned char* row = file.data() + fileHeaderSize + infoHeaderSize + y * rowSize;
        const unsigned char* source = rgba + static_cast<size_t>(y) * width * 4;
        for (unsigned int x = 0; x < width; ++x) {
            row[x * 3 + 0] = source[x * 4 + 2];  // BMP stores blue, green, red
            row[x * 3 + 1] = source[x * 4 + 1];
            row[x * 3 + 2] = source[x * 4 + 0];
        }
    }

    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(file.data()), static_cast<std::streamsize>(file.size()));
    print(out ? "Saved %s\n" : "Could not write %s\n", path.c_str());
}

//----------------------------------------------------------------------------
void
SamplesGame::handleArguments() {
    int argc = 0;
    char** argv = nullptr;
    getArguments(&argc, &argv);

    // --screenshots goes with --all, in either order.
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::string(argv[i]) == "--screenshots") {
            _screenshotFolder = argv[i + 1];
            std::error_code error;
            std::filesystem::create_directories(_screenshotFolder, error);
        }
    }

    for (int i = 1; i + 1 < argc; ++i) {
        const std::string option = argv[i];
        if (option == "--sample") {
            if (!runSampleByTitle(argv[i + 1]))
                Log::Warning("There is no sample called '{}'.", argv[i + 1]);
            return;
        }
        if (option == "--all") {
            _tourTimePerSample = std::max(1.0f, static_cast<float>(std::atof(argv[i + 1]))) * 1000.0f;
            for (const auto& list : samples())
                for (const auto& record : list)
                    _tour.push_back(record.title);
            runNextTourSample();
            return;
        }
    }
}

//----------------------------------------------------------------------------
bool
SamplesGame::runSampleByTitle(const std::string& title) {
    for (const auto& list : samples()) {
        for (const auto& record : list) {
            if (record.title == title) {
                print("Running sample: %s\n", title.c_str());
                _sampleSelectForm->setEnabled(false);
                runSample(record.create);
                return true;
            }
        }
    }
    return false;
}

//----------------------------------------------------------------------------
/** Prints memory use in megabytes, after a label. */
static void
printMemoryUsage(const char* label, const MemoryUsage& usage) {
    constexpr double kMegabyte = 1024.0 * 1024.0;
    print("%s: heap %.1f MB used, %.1f MB reserved; GPU textures %.1f MB, buffers %.1f MB\n", label,
          usage.heapUsed / kMegabyte, usage.heapReserved / kMegabyte, usage.textureBytes / kMegabyte,
          usage.bufferBytes / kMegabyte);
}

//----------------------------------------------------------------------------
void
SamplesGame::runNextTourSample() {
    // Switching samples loads and frees; it runs in a frame, so it says that it allocates.
    const AllowAllocationScope switching;

    // Report the sample that is ending, while its resources are still loaded.
    if (_tourIndex > 0) {
        const MemoryUsage usage = getMemoryUsage();
        printMemoryUsage(("Memory in " + _tour[_tourIndex - 1]).c_str(), usage);
        _peakMemory.heapUsed = std::max(_peakMemory.heapUsed, usage.heapUsed);
        _peakMemory.heapReserved = std::max(_peakMemory.heapReserved, usage.heapReserved);
        _peakMemory.textureBytes = std::max(_peakMemory.textureBytes, usage.textureBytes);
        _peakMemory.bufferBytes = std::max(_peakMemory.bufferBytes, usage.bufferBytes);
        // Frame figures over the second half of the sample, after it has loaded.
        if (_tourMeasureFrame > 0 && _tourFrames > _tourMeasureFrame) {
            const unsigned int frames = _tourFrames - _tourMeasureFrame;
            const double seconds = (getAbsoluteTime() - _tourMeasureStart) / 1000.0;
            print("Frame time in %s: %.2f ms in update and render, %.0f frames per second\n",
                  _tour[_tourIndex - 1].c_str(), _tourCpuTime / frames, seconds > 0.0 ? frames / seconds : 0.0);
        }
#ifdef GP_USE_MEM_LEAK_DETECTION
        stopAllocationProfile();
#endif
        // Allocations over the second half: a running frame should make none.
        if constexpr (kAllocationStats) {
            if (_tourMeasureFrame > 0 && _tourFrames > _tourMeasureFrame) {
                const AllocationStats stats = getAllocationStats();
                const std::uint64_t allocations = stats.total.allocations - _tourMeasureStats.total.allocations;
                const std::uint64_t unexpected = stats.unexpected - _tourMeasureStats.unexpected;
                print("Allocations per frame in %s: %.1f\n", _tour[_tourIndex - 1].c_str(),
                      static_cast<double>(allocations) / (_tourFrames - _tourMeasureFrame));
                if (unexpected > 0) {
                    print("ALLOCATED: %s made %llu allocations in its running frames.\n", _tour[_tourIndex - 1].c_str(),
                          static_cast<unsigned long long>(unexpected));
                    _tourAllocated = true;
                }
#ifdef GP_USE_MEM_LEAK_DETECTION
                if (allocations > 0)
                    printAllocationProfile(3);
#endif
            }
        }
    }

    _tourElapsed = 0.0f;
    _tourFrames = 0;
    _tourMeasureFrame = 0;
    _screenshotRequested = false;
    _screenshotTaken = false;
    if (_tourIndex >= _tour.size()) {
        exitActiveSample();
        printMemoryUsage("Peak memory", _peakMemory);
        if constexpr (kAllocationStats) {
            const AllocationStats stats = getAllocationStats();
            for (std::size_t i = 0; i < kAllocationTagCount; ++i) {
                const AllocationCounters& tag = stats.byTag[i];
                print("Allocations by %s: %llu, %.1f MB at most\n", getAllocationTagName(static_cast<AllocationTag>(i)),
                      static_cast<unsigned long long>(tag.allocations), tag.peakBytes / (1024.0 * 1024.0));
            }
        }
        print("All %zu samples ran.\n", _tour.size());
        // A sample that allocated in its running frames fails the tour.
        exit(_tourAllocated ? 1 : 0);
        return;
    }
    // Each sample starts from the same random numbers, so what it shows (the Billboards sample's
    // grass, for example) does not depend on how many the samples before it used.
    std::srand(1);
    std::ignore = runSampleByTitle(_tour[_tourIndex++]);
}

//----------------------------------------------------------------------------
void
SamplesGame::finalize() noexcept {
    if (_activeSample)
        _activeSample->finalize();
    _activeSample.reset();
    _sampleSelectForm.reset();
}

//----------------------------------------------------------------------------
void
SamplesGame::update(float elapsedTime) noexcept {
    if (_tourTimePerSample > 0.0f) {
        _tourFrameStart = getAbsoluteTime();
        _tourElapsed += elapsedTime;
        ++_tourFrames;
        if (_tourMeasureFrame == 0 && _tourElapsed >= _tourTimePerSample / 2) {
            _tourMeasureFrame = _tourFrames;
            _tourMeasureStart = _tourFrameStart;
            _tourCpuTime = 0.0;
            _tourMeasureStats = getAllocationStats();
#ifdef GP_USE_MEM_LEAK_DETECTION
            startAllocationProfile();
#endif
        }
        if (_tourElapsed >= _tourTimePerSample) {
            // Let render() save this sample's last frame first, then move on.
            if (!_screenshotFolder.empty() && !_screenshotTaken)
                _screenshotRequested = true;
            else {
                runNextTourSample();
                return;
            }
        }
    }

    if (_activeSample) {
        Gamepad* gamepad = getGamepad(0);
        if (gamepad && gamepad->isButtonDown(Gamepad::BUTTON_MENU2)) {
            exitActiveSample();
            return;
        }

        Sample::getFreeCamera().update(elapsedTime);
        _activeSample->update(elapsedTime);
        return;
    }

    _sampleSelectForm->update(elapsedTime);
}

//----------------------------------------------------------------------------
void
SamplesGame::render(float elapsedTime) noexcept {
    if (_activeSample) {
        _activeSample->render(elapsedTime);

        // Draw back arrow
        _font->start();
        _font->drawText("<<", getWidth() - 40, 20, Vector4::one(), 28);
        _font->finish();

        if (_screenshotRequested && !_screenshotTaken && _tourIndex > 0) {
            const AllowAllocationScope saving;
            std::string name = _tour[_tourIndex - 1];
            std::replace(name.begin(), name.end(), ' ', '_');
            char prefix[8];
            std::snprintf(prefix, sizeof(prefix), "%02zu-", _tourIndex);
            saveScreenshot(_screenshotFolder + "/" + prefix + name + ".bmp");
            _screenshotTaken = true;
        }
        if (_tourMeasureFrame > 0)
            _tourCpuTime += getAbsoluteTime() - _tourFrameStart;
        return;
    }
    // Clear the color and depth buffers
    clear(CLEAR_COLOR_DEPTH, Vector4::zero(), 1.0f, 0);
    _sampleSelectForm->draw();
}

//----------------------------------------------------------------------------
void
SamplesGame::resizeEvent(unsigned int width, unsigned int height) noexcept {
    setViewport(OnePlay::Graphics::Rectangle(width, height));
}

//----------------------------------------------------------------------------
void
SamplesGame::touchEvent(Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) noexcept {
    if (_activeSample) {
        if (evt == Touch::TOUCH_PRESS && x >= ((int)getWidth() - 80) && y <= 80) {
            exitActiveSample();
        } else {
            Sample::getFreeCamera().touchEvent(evt, x, y, contactIndex);
            _activeSample->touchEvent(evt, x, y, contactIndex);
        }
        return;
    }
}

//----------------------------------------------------------------------------
void
SamplesGame::keyEvent(Keyboard::KeyEvent evt, Keyboard::Key key) noexcept {
    if (_activeSample) {
        if (key == Keyboard::KEY_MENU || (evt == Keyboard::KEY_PRESS && (key == Keyboard::KEY_ESCAPE))) {
            // Pressing escape exits the active sample
            exitActiveSample();
        } else {
            Sample::getFreeCamera().keyEvent(evt, key);
            _activeSample->keyEvent(evt, key);
        }
        return;
    }
    if (evt == Keyboard::KEY_PRESS) {
        switch (key) {
            case Keyboard::KEY_ESCAPE: exit(); break;
            default: break;
        }
    }
}

//----------------------------------------------------------------------------
bool
SamplesGame::mouseEvent(Mouse::MouseEvent evt, int x, int y, int wheelDelta) noexcept {
    if (_activeSample) {
        return _activeSample->mouseEvent(evt, x, y, wheelDelta);
    }
    return false;
}

//----------------------------------------------------------------------------
void
SamplesGame::menuEvent() {
    exitActiveSample();
}

//----------------------------------------------------------------------------
void
SamplesGame::gestureSwipeEvent(int x, int y, int direction) noexcept {
    if (_activeSample)
        _activeSample->gestureSwipeEvent(x, y, direction);
}

//----------------------------------------------------------------------------
void
SamplesGame::gesturePinchEvent(int x, int y, float scale) noexcept {
    if (_activeSample)
        _activeSample->gesturePinchEvent(x, y, scale);
}

//----------------------------------------------------------------------------
void
SamplesGame::gestureTapEvent(int x, int y) noexcept {
    if (_activeSample)
        _activeSample->gestureTapEvent(x, y);
}

//----------------------------------------------------------------------------
void
SamplesGame::gestureLongTapEvent(int x, int y, float duration) noexcept {
    if (_activeSample)
        _activeSample->gestureLongTapEvent(x, y, duration);
}

//----------------------------------------------------------------------------
void
SamplesGame::gestureDragEvent(int x, int y) noexcept {
    if (_activeSample)
        _activeSample->gestureDragEvent(x, y);
}

//----------------------------------------------------------------------------
void
SamplesGame::gestureDropEvent(int x, int y) noexcept {
    if (_activeSample)
        _activeSample->gestureDropEvent(x, y);
}

//----------------------------------------------------------------------------
void
SamplesGame::controlEvent(Control* control, Control::Event evt) noexcept {
    // Each button of the menu is named after its sample.
    std::ignore = runSampleByTitle(control->getId());
}

//----------------------------------------------------------------------------
void
SamplesGame::gamepadEvent(Gamepad::GamepadEvent evt, Gamepad* gamepad) noexcept {
    if (_activeSample)
        _activeSample->gamepadEvent(evt, gamepad);
}

//----------------------------------------------------------------------------
void
SamplesGame::runSample(SampleFactory create) {
    // Loading a sample allocates, in a frame; its first frames too, as they make GPU objects.
    const AllowAllocationScope loading;
    exitActiveSample();

    _activeSample = create();
    _activeSample->initialize();
    restartAllocationWarmup();
}

//----------------------------------------------------------------------------
void
SamplesGame::exitActiveSample() {
    const AllowAllocationScope unloading;
    Gamepad* virtualGamepad = getGamepad(0, false);
    if (virtualGamepad && virtualGamepad->isVirtual()) {
        VirtualGamepad::getForm(virtualGamepad)->setEnabled(false);
    }

    if (_activeSample) {
        _activeSample->finalize();
        _activeSample.reset();
        purgeUnused();  // forget the sample's assets in the caches

        _sampleSelectForm->setEnabled(true);
        _sampleSelectForm->setFocus();
    }

    // Reset some game options
    setMultiTouch(false);
    setMouseCaptured(false);
}

//----------------------------------------------------------------------------
void
SamplesGame::addSample(const std::string& category, const std::string& title, SampleFactory create,
                       unsigned int order) {
    std::vector<std::string>& titles = categories();
    auto itr = std::ranges::find(titles, category);
    if (itr == titles.end())
        itr = titles.insert(titles.end(), category);

    std::vector<SampleRecordList>& lists = samples();
    lists.resize(titles.size());
    lists[static_cast<std::size_t>(itr - titles.begin())].push_back(SampleRecord{title, create, order});
}

//----------------------------------------------------------------------------
std::vector<std::string>&
SamplesGame::categories() {
    static std::vector<std::string> titles{"Graphics", "Physics", "Media", "Input"};
    return titles;
}

//----------------------------------------------------------------------------
std::vector<SamplesGame::SampleRecordList>&
SamplesGame::samples() {
    static std::vector<SampleRecordList> lists(categories().size());
    return lists;
}

//----------------------------------------------------------------------------
SamplesGame*
SamplesGame::getInstance() {
    return &game;
}
