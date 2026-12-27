// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

// Corresponding header include
#include "console.h"

// Standard C++ library includes
#include <cassert>
#include <format>
#include <string>
#include <vector>

// 3rd party library includes

// FIFE includes
#include "commandline.h"
#include "gui/fifechan/fifechanmanager.h"
#include "util/base/exception.h"
#include "util/log/logger.h"
#include "util/time/timemanager.h"
#include "video/renderbackend.h"

namespace FIFE
{
    namespace
    {
        [[maybe_unused]] Logger& _log()
        {
            static Logger log(LM_CONSOLE);
            return log;
        }
    } // namespace

    Console::Console() :

        m_isAttached(false),
        m_consoleexec(nullptr),
        m_input(new CommandLine()),
        m_output(new fcn::TextBox()),
        m_outputscrollarea(new fcn::ScrollArea(m_output)),
        m_status(new fcn::Label()),
        m_toolsbutton(new fcn::Button("Tools")),
        m_prompt("-- "),
        m_hiddenPos(0),
        m_animationDelta(0),
        m_hiding(true)
    {
        reLayout();

        add(m_outputscrollarea);
        add(m_input);
        add(m_status);
        add(m_toolsbutton);

        setOpaque(true);

        m_input->setCallback([this](std::string const & command) {
            execute(command);
        });

        m_fpsTimer.setInterval(500);
        m_fpsTimer.setCallback([this] {
            updateCaption();
        });

        m_animationTimer.setInterval(20);
        m_animationTimer.setCallback([this] {
            updateAnimation();
        });

        m_toolsbutton->addActionListener(this);
        m_toolsbutton->setFocusable(false);
        m_input->addFocusListener(this);
    }

    void Console::reLayout()
    {
        int32_t const w        = RenderBackend::instance()->getScreenWidth() * 4 / 5;
        int32_t const h        = RenderBackend::instance()->getScreenHeight() * 4 / 5;
        int32_t const b        = 0;
        int32_t const input_h  = getFont()->getHeight();
        int32_t const bbar_h   = input_h;
        int32_t const button_w = 80;

        fcn::Color const black(0x00, 0, 0, 0xff);
        fcn::Color const white(0xff, 0xff, 0xff, 0xff);
        fcn::Color const dark(50, 60, 50, 0xff);

        setSize(w, h);
        setPosition(static_cast<int>((RenderBackend::instance()->getScreenWidth() - static_cast<uint32_t>(w)) / 2), -h);
        setBorderSize(0);

        setForegroundColor(white);
        setBackgroundColor(black);
        setBaseColor(dark);

        setSize(w, h);

        m_outputscrollarea->setSize(w - (2 * b), h - input_h - (3 * b) - bbar_h);
        m_outputscrollarea->setPosition(b, 0);

        m_input->setPosition(b, h - input_h - b - bbar_h);
        m_input->setSize(w - (2 * b), input_h);

        m_status->setPosition(b, h - b - bbar_h);
        m_status->setSize(w - (2 * b), bbar_h);

        m_toolsbutton->setPosition(w - button_w, h - b - bbar_h);
        m_toolsbutton->setSize(button_w, bbar_h);

        m_output->setBackgroundColor(black);
        m_output->setFocusable(false);

        m_outputscrollarea->setBackgroundColor(black);
        m_outputscrollarea->setBaseColor(dark);

        m_input->setForegroundColor(white);
        m_input->setBackgroundColor(black);

        m_status->setForegroundColor(white);
        m_status->setBackgroundColor(black);

        m_toolsbutton->setForegroundColor(white);
        m_toolsbutton->setBackgroundColor(black);
        m_toolsbutton->setBaseColor(dark);

        m_hiddenPos      = -h;
        m_animationDelta = h / 6;
    }

    Console::~Console()
    {
        doHide();

        remove(m_input);
        remove(m_outputscrollarea);
        remove(m_status);

        delete m_output;
        delete m_input;
        delete m_outputscrollarea;
        delete m_status;
        delete m_toolsbutton;
    }

    void Console::updateCaption()
    {
        std::string caption = "FIFE Console - FPS: ";
        double const fps    = 1e3 / TimeManager::instance()->getAverageFrameTime();
        caption += std::to_string(fps);
        m_status->setCaption(caption);
    }

    void Console::updateAnimation()
    {
        if (m_hiding) {
            setPosition(getX(), getY() - m_animationDelta);
            if (getY() <= m_hiddenPos) {
                doHide();
                m_animationTimer.stop();
            }
        } else {
            setPosition(getX(), getY() + m_animationDelta);
            if (getY() >= 0) {
                setPosition(getX(), 0);
                m_animationTimer.stop();
            }
        }
    }

    void Console::clear()
    {
        m_output->setText("");
    }

    void Console::doShow()
    {
        if (m_isAttached) {
            return;
        }
        m_isAttached = true;
        FifechanManager::instance()->add(this);
        FifechanManager::instance()->getTopContainer()->moveToTop(this);
        // Assure the input field is focused when shown.
        m_input->requestFocus();

        m_fpsTimer.start();
    }

    void Console::doHide()
    {
        if (!m_isAttached) {
            return;
        }
        m_isAttached = false;
        FifechanManager::instance()->remove(this);
        m_fpsTimer.stop();
    }

    void Console::show()
    {
        if (m_hiding) {
            m_hiding = false;
            doShow();
            m_animationTimer.start();
        }
    }

    void Console::hide()
    {
        if (!m_hiding) {
            m_hiding = true;
            m_animationTimer.start();
        }
    }

    void Console::toggleShowHide()
    {
        m_hiding = !m_hiding;
        if (!m_hiding) {
            doShow();
        }
        m_animationTimer.start();
    }

    void Console::execute(std::string const & cmd)
    {
        FL_DBG(_log(), std::format("in execute with command {}", cmd));
        if (cmd.empty()) {
            return;
        }

        // copy input to output
        println(m_prompt + cmd);

        // run the command
        try {
            if (m_consoleexec != nullptr) {
                std::string const resp = m_consoleexec->onConsoleCommand(cmd);
                println(resp);
            } else {
                // FL_WARN(_log(), std::format("ConsoleExecuter not bind, but command received: {}", cmd));
            }
        } catch (std::exception const & e) {
            FL_WARN(_log(), std::format("Console command raised exception: {}", e.what()));
            println(std::string("Error: ") + e.what());
        } catch (...) {
            FL_WARN(_log(), "Console command raised unknown exception");
            println("Error: unknown exception");
        }
    }

    ConsoleExecuter* Console::getConsoleExecuter() const
    {
        return m_consoleexec;
    }

    void Console::println(std::string const & s)
    {
        assert(m_output);

        // Add the text in rows
        std::istringstream iss(s); // NOLINT(bugprone-unused-local-non-trivial-variable): used by std::getline below
        std::string line;
        while (std::getline(iss, line)) {
            m_output->addRow(line);
        }

        // Assure the maximum number of rows
        unsigned const rows = static_cast<unsigned>(m_output->getNumberOfRows());
        if (rows > m_maxOutputRows) {
            unsigned const firstRow = rows - m_maxOutputRows;
            std::vector<std::string> rows_text;
            for (unsigned i = firstRow; i < rows; ++i) {
                rows_text.push_back(m_output->getTextRow(static_cast<int>(i)));
            }
            m_output->setText("");
            for (auto const & i : rows_text) {
                m_output->addRow(i);
            }
        }

        // Assure the new text is visible
        fcn::Rectangle const rect(0, m_output->getHeight(), 0, 0);
        m_outputscrollarea->showWidgetPart(m_output, rect);
    }

    void Console::action([[maybe_unused]] fcn::ActionEvent const & event)
    {
        if (m_consoleexec != nullptr) {
            m_consoleexec->onToolsClick();
        } else {
            // FL_WARN(_log(), "ConsoleExecuter not bind, but tools button clicked");
        }
    }

    void Console::setConsoleExecuter(ConsoleExecuter* const consoleexec)
    {
        m_consoleexec = consoleexec;
    }

    void Console::removeConsoleExecuter()
    {
        m_consoleexec = nullptr;
    }

    void Console::setIOFont(fcn::Font* font)
    {
        m_input->setFont(font);
        m_output->setFont(font);
    }

    void Console::focusLost(fcn::Event const & event)
    {
        static_cast<void>(event);
        hide();
    }
} // namespace FIFE
