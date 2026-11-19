#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#ifndef DESKTOPUI_API
#define DESKTOPUI_API
#endif

// Engine-independent state machine used by the UObject manager and native tests.
namespace DesktopUIModel
{
struct Vec2 { double X = 0, Y = 0; };
struct Config
{
    Vec2 DefaultSize{720, 480}, MinimumSize{320, 220};
    bool Resizable = true, Minimizable = true, Multiple = false;
};
struct Window
{
    uint64_t Id = 0;
    std::string AppId;
    Config Options;
    Vec2 Position, Size;
    bool Minimized = false;
};
struct OpenResult { uint64_t Id = 0; bool Created = false; };

class DESKTOPUI_API Model
{
public:
    bool Register(const std::string& AppId, Config Options);
    OpenResult Open(const std::string& AppId);
    bool Close(uint64_t Id);
    bool Focus(uint64_t Id);
    bool Minimize(uint64_t Id);
    bool Restore(uint64_t Id);
    bool Move(uint64_t Id, Vec2 Position);
    bool Resize(uint64_t Id, Vec2 Size);
    bool SetWorkArea(Vec2 Size);
    const Window* Find(uint64_t Id) const;
    uint64_t Active() const { return ActiveId; }
    const std::vector<uint64_t>& Stacking() const { return Order; }
    const std::unordered_map<uint64_t, Window>& Windows() const { return Instances; }
    Vec2 WorkArea() const { return Area; }
private:
    void Clamp(Window& Item);
    std::unordered_map<std::string, Config> Registry;
    std::unordered_map<uint64_t, Window> Instances;
    std::vector<uint64_t> Order;
    uint64_t NextId = 1, ActiveId = 0;
    Vec2 Area{1280, 672};
};
}
