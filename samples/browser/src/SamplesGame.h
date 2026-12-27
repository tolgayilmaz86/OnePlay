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
#pragma once

#include <vector>

#include "OnePlayAll.h"
#include "Sample.h"

/**
 * Macro for adding a sample. The purpose is to put the code that adds the sample in the class's cpp file.
 */
#define ADD_SAMPLE(cateogry, title, className, order)                           \
    static std::unique_ptr<Sample> _createSample() {                            \
        return std::make_unique<className>();                                   \
    }                                                                           \
    struct _foo##className {                                                    \
        _foo##className() {                                                     \
            SamplesGame::addSample((cateogry), (title), &_createSample, order); \
        }                                                                       \
    };                                                                          \
    static _foo##className _f;

/**
 * Main game class.
 */
class SamplesGame : public Game {
public:
    /**
     * Function that creates a sample.
     */
    using SampleFactory = std::unique_ptr<Sample> (*)();

    /**
     * Constructor.
     */
    SamplesGame() = default;

    void resizeEvent(unsigned int width, unsigned int height) noexcept override;

    void keyEvent(Keyboard::KeyEvent evt, Keyboard::Key key) noexcept override;

    void touchEvent(Touch::TouchEvent evt, int x, int y, unsigned int contactIndex) noexcept override;

    bool mouseEvent(Mouse::MouseEvent evt, int x, int y, int wheelDelta) noexcept override;

    void menuEvent();

    void gestureSwipeEvent(int x, int y, int direction) noexcept override;

    void gesturePinchEvent(int x, int y, float scale) noexcept override;

    void gestureTapEvent(int x, int y) noexcept override;

    void gestureLongTapEvent(int x, int y, float duration) noexcept override;

    void gestureDragEvent(int x, int y) noexcept override;

    void gestureDropEvent(int x, int y) noexcept override;

    void controlEvent(Control* control, Control::Event evt) noexcept;

    void gamepadEvent(Gamepad::GamepadEvent evt, Gamepad* gamepad) noexcept override;

    /**
     * Adds a sample.
     *
     * @param category The cateogry title to group the sample in.
     * @param title The title string of the sample.
     * @param create The function that creates the sample.
     * @param order The order of the sample. Samples are sorted lowest order to highest.
     */
    static void addSample(const std::string& category, const std::string& title, SampleFactory create,
                          unsigned int order);

    static SamplesGame* getInstance();

protected:
    /**
     * @see Game::initialize
     */
    void initialize() noexcept override;

    /**
     * @see Game::finalize
     */
    void finalize() noexcept override;

    /**
     * @see Game::update
     */
    void update(float elapsedTime) noexcept override;

    /**
     * @see Game::render
     */
    void render(float elapsedTime) noexcept override;

private:
    /**
     * Run the given sample.
     *
     * @param create The function that creates the sample.
     */
    void runSample(SampleFactory create);

    /**
     * Handles the activate when the user touches or clicks on a part of the screen.
     *
     * @param x The x-coordinate in screen space where the user clicked.
     * @param y The y-coordinate in screen space where the user clicked.
     */
    void activate(int x, int y);

    /**
     * Exits the active sample and returns to the main menu.
     */
    void exitActiveSample();

    /**
     * Draws the main menu, which is a list of all the available samples.
     */
    void drawTextMenu();

    /**
     * Reads the command line. It is mainly for testing a build without clicking through the menu:
     *
     *   --sample "<title>"      runs the sample with that title, such as --sample "Post Process".
     *   --all <seconds>         runs every sample in menu order for that many seconds each, then exits.
     *                           It prints each sample's memory use, and the peaks at the end.
     *   --screenshots <folder>  with --all, saves the last frame of each sample there as a BMP file.
     */
    void handleArguments();

    /**
     * Runs the sample with the given menu title.
     *
     * @return false if no sample has that title.
     */
    bool runSampleByTitle(const std::string& title);

    /**
     * Runs the next sample of the --all tour, or exits the game after the last one.
     */
    void runNextTourSample();

private:
    struct SampleRecord {
        std::string title;
        SampleFactory create{nullptr};
        unsigned int order{0};

        bool operator<(const SampleRecord& v) const {
            return order < v.order;
        }
    };

    using SampleRecordList = std::vector<SampleRecord>;

    /**
     * The category titles. Samples register themselves during static initialization, so the list
     * is a function-local static, made on first use.
     */
    static std::vector<std::string>& categories();

    /**
     * The samples of each category, in the order they were added: the index in categories() is the
     * index here, so both have the same size.
     */
    static std::vector<SampleRecordList>& samples();

    std::unique_ptr<Sample> _activeSample;
    FontPtr _font{nullptr};
    FormPtr _sampleSelectForm{nullptr};

    std::vector<std::string> _tour;     // --all: titles of the samples to run, in menu order.
    size_t _tourIndex{0};               // --all: index of the next sample in _tour.
    float _tourTimePerSample{0.0f};     // --all: milliseconds per sample; 0 when not touring.
    float _tourElapsed{0.0f};           // --all: milliseconds the current sample has run.
    std::string _screenshotFolder;      // --screenshots: where to save each sample's last frame.
    bool _screenshotRequested{false};   // Set by update(), done by render() after drawing.
    bool _screenshotTaken{false};       // Whether the current sample's screenshot is saved.
    MemoryUsage _peakMemory;            // --all: the highest memory use seen after any sample.
    unsigned int _tourFrames{0};        // --all: frames the current sample has run.
    unsigned int _tourMeasureFrame{0};  // --all: frame at which measuring started (second half).
    double _tourMeasureStart{0.0};      // --all: time at which measuring started, in milliseconds.
    double _tourFrameStart{0.0};        // --all: time at which the current frame's update started.
    double _tourCpuTime{0.0};           // --all: milliseconds spent in update and render since then.
    AllocationStats _tourMeasureStats;  // --all: the allocation counts at that frame.
    bool _tourAllocated{false};         // --all: whether a sample allocated in its running frames.

    /** The connections to the controls' signals, which end with this object. */
    std::vector<ScopedConnection> _connections;
};
