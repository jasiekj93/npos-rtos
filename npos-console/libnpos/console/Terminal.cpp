#include "Terminal.hpp"

#include <libnpos/console/utils/Text.hpp>

using namespace npos;
using namespace npos::console;

Terminal::Terminal(Output& output, ProgramStorageInt& programs)
    : output(output)
    , programs(programs)
{
} 

bool Terminal::addProgram(Program& program)
{
    if(programs.full())
        return false;

    program.setHost(this);
    programs.push_back(&program);
    return true;
}

void Terminal::start()
{
    sys::Lock lock(mutex, sys::Lock::WAIT);

    prompt();
    flush();
}

void Terminal::process(etl::span<const uint8_t> input)
{
    sys::Lock lock(mutex, sys::Lock::WAIT);

    for(auto byte : input)
        onByte(byte);

    flush();
}

void Terminal::log(sys::log::Level level, etl::string_view source, etl::string_view message, bool overflow)
{
    sys::Lock lock(mutex, sys::Lock::WAIT);

    put(level, source, message, overflow);
}

bool Terminal::tryLog(sys::log::Level level, etl::string_view source, etl::string_view message, bool overflow)
{
    sys::Lock lock(mutex);

    if(not lock.owns())
        return false;

    put(level, source, message, overflow);
    return true;
}

void Terminal::put(sys::log::Level level, etl::string_view source, etl::string_view message, bool overflow)
{
    if(level < logLevel)
        return;

    // All or nothing: a log that does not fit is taken back, a half of a line would be worse than none.
    auto size = pending.size();
    auto last = lastOutput;
    flushAllowed = false;
    overflowed = false;

    if(promptShown)
        emit("\r\x1b[K");

    if(droppedLogs > 0)
    {
        etl::string<40> notice("[");
        utils::text::appendNumber(notice, static_cast<uint32_t>(droppedLogs));
        notice.append(" logs lost]\r\n");
        emit(etl::string_view(notice.c_str(), notice.size()));
    }

    emit("[");
    emit(source);
    emit(" ");
    emit(utils::text::syslogLevel(level));

    if(overflow)
        emit("!!!");

    emit("] ");
    emit(message);
    emit("\r\n");

    if(promptShown)
        redraw();

    flushAllowed = true;

    if(overflowed)
    {
        pending.resize(size);
        lastOutput = last;
        overflowed = false;
        droppedLogs++;
    }
    else
        droppedLogs = 0;
}

void Terminal::print(etl::string_view text)
{
    emit(text);
}

etl::string_view Terminal::getWorkingDirectory() const
{
    return etl::string_view(cwd.c_str(), cwd.size());
}

bool Terminal::setWorkingDirectory(etl::string_view path)
{
    if(path.size() > cwd.max_size())
        return false;

    cwd.assign(path.data(), path.size());
    return true;
}

void Terminal::emit(etl::string_view text)
{
    for(auto c : text)
    {
        if(overflowed)
            return;

        size_t needed = (c == '\n' and lastOutput != '\r') ? 2 : 1;

        if(pending.available() < needed)
        {
            if(not flushAllowed)
            {
                overflowed = true;
                return;
            }

            flush();
        }

        if(needed == 2)
            pending.push_back('\r');

        pending.push_back(static_cast<uint8_t>(c));
        lastOutput = c;
    }
}

void Terminal::onByte(uint8_t c)
{
    switch(escape)
    {
    case Escape::ESC:
        if(c == '[')
        {
            escape = Escape::CSI;
            param = 0;
            afterSeparator = false;
        }
        else
            escape = (c == 'O') ? Escape::SS3 : Escape::NONE;
        return;

    case Escape::SS3:
        escape = Escape::NONE;
        return onSequence(c, 0);

    case Escape::CSI:
        if(c >= '0' and c <= '9')
        {
            if(not afterSeparator)
                param = param * 10 + (c - '0');
        }
        else if(c == ';')
            afterSeparator = true;
        else if(c >= 0x40 and c <= 0x7e)
        {
            escape = Escape::NONE;
            onSequence(c, param);
        }
        return;

    case Escape::NONE:
        break;
    }

    bool skipLineFeed = (c == '\n' and lastInput == '\r');
    lastInput = c;

    if(skipLineFeed)
        return;

    switch(c)
    {
    case 0x1b: escape = Escape::ESC; break;
    case '\r':
    case '\n': enter(); break;
    case 0x7f:
    case 0x08: backspace(); break;
    case 0x01: moveTo(0); break;
    case 0x05: moveTo(line.size()); break;
    case 0x15: replaceLine(etl::string_view()); break;
    case 0x03:
        escape = Escape::NONE;
        historyIndex = -1;
        print("^C\r\n");
        prompt();
        break;
    default:
        if(c >= 0x20 and c < 0x7f)
            insert(static_cast<char>(c));
        break;
    }
} 

void Terminal::onSequence(uint8_t final, size_t number)
{
    switch(final)
    {
    case 'A': return historyPrevious();
    case 'B': return historyNext();
    case 'C': return moveTo(cursor + 1);
    case 'D': return moveTo(cursor > 0 ? cursor - 1 : 0);
    case 'H': return moveTo(0);
    case 'F': return moveTo(line.size());
    case '~':
        if(number == 1 or number == 7)
            moveTo(0);
        else if(number == 4 or number == 8)
            moveTo(line.size());
        else if(number == 3)
            erase();
        return;
    default:
        return;
    }
}

void Terminal::historyPrevious()
{
    if(historyIndex + 1 >= static_cast<int>(historyCount))
        return;

    if(historyIndex < 0)
        draft = line;

    historyIndex++;
    replaceLine(etl::string_view(history[historyIndex].c_str(), history[historyIndex].size()));
}

void Terminal::historyNext()
{
    if(historyIndex < 0)
        return;

    historyIndex--;

    if(historyIndex < 0)
        replaceLine(etl::string_view(draft.c_str(), draft.size()));
    else
        replaceLine(etl::string_view(history[historyIndex].c_str(), history[historyIndex].size()));
}

void Terminal::remember()
{
    if(line.empty() or (historyCount > 0 and history[0] == line))
        return;

    for(size_t i = HISTORY_SIZE - 1; i > 0; i--)
        history[i] = history[i - 1];

    history[0] = line;

    if(historyCount < HISTORY_SIZE)
        historyCount++;
}

void Terminal::insert(char c)
{
    if(line.full())
        return;

    if(cursor == line.size())
    {
        line.push_back(c);
        cursor++;
        print(etl::string_view(&c, 1));
    }
    else
    {
        line.insert(line.begin() + cursor, c);
        cursor++;
        redraw();
    }

    historyIndex = -1;
}

void Terminal::backspace()
{
    if(cursor == 0)
        return;

    cursor--;
    erase();
}

void Terminal::erase()
{
    if(cursor >= line.size())
        return;

    line.erase(line.begin() + cursor);
    historyIndex = -1;
    redraw();
}

void Terminal::moveTo(size_t position)
{
    if(position > line.size())
        position = line.size();

    if(position < cursor)
        move(cursor - position, 'D');
    else if(position > cursor)
        move(position - cursor, 'C');

    cursor = position;
}

void Terminal::move(size_t count, char direction)
{
    etl::string<12> sequence("\x1b[");
    char digits[8];
    size_t length = 0;

    for(; count > 0 and length < sizeof(digits); count /= 10)
        digits[length++] = static_cast<char>('0' + count % 10);

    while(length > 0)
        sequence.push_back(digits[--length]);

    sequence.push_back(direction);
    print(etl::string_view(sequence.c_str(), sequence.size()));
}

void Terminal::redraw()
{
    print("\r");
    printPrompt();
    print(etl::string_view(line.c_str(), line.size()));
    print("\x1b[K");

    if(cursor < line.size())
        move(line.size() - cursor, 'D');
}

void Terminal::replaceLine(etl::string_view text)
{
    line.assign(text.data(), text.size());
    cursor = line.size();
    redraw();
}

void Terminal::enter()
{
    print("\r\n");
    promptShown = false;
    remember();
    historyIndex = -1;
    execute();
}

void Terminal::execute()
{
    auto rest = etl::string_view(line.c_str(), line.size());
    auto command = utils::text::token(rest);

    if(command.empty())
        return prompt();

    if(command == "help")
        return help();

    if(command == "clear")
    {
        print("\x1b[2J\x1b[H");
        return prompt();
    }

    for(auto program : programs)
    {
        if(program->getName() == command)
        {
            program->start(rest);

            // The program may leave the cursor in the middle of a line.
            if(lastOutput != '\n')
                print("\r\n");

            return prompt();
        }
    }

    print(command);
    print(": command not found\r\n");
    prompt();
}

void Terminal::help()
{
    print("help - list commands\r\nclear - clear screen\r\n");

    for(auto program : programs)
    {
        print(program->getDescription());
        print("\r\n");
    }

    prompt();
}

void Terminal::prompt()
{
    line.clear();
    cursor = 0;
    promptShown = true;
    printPrompt();
}

void Terminal::printPrompt()
{
    if(customPrompt.has_value())
        print(customPrompt.value());
    else
        print("npos:");

    print(etl::string_view(cwd.c_str(), cwd.size()));
    print("> ");
}

void Terminal::flush()
{
    if(pending.empty())
        return;

    output.write(etl::span<const uint8_t>(pending.data(), pending.size()));
    pending.clear();
}
