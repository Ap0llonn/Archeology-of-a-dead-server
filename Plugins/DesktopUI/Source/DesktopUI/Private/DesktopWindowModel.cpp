#include "DesktopWindowModel.h"
#include <algorithm>
#include <cmath>
namespace DesktopUIModel
{
static bool Finite(Vec2 V) { return std::isfinite(V.X) && std::isfinite(V.Y); }
bool Model::Register(const std::string& Id, Config C)
{
    if (Id.empty() || Registry.count(Id) || !Finite(C.DefaultSize) || !Finite(C.MinimumSize) ||
        C.DefaultSize.X <= 0 || C.DefaultSize.Y <= 0 || C.MinimumSize.X <= 0 || C.MinimumSize.Y <= 0) return false;
    Registry.emplace(Id, C); return true;
}
OpenResult Model::Open(const std::string& Id)
{
    auto Definition = Registry.find(Id);
    if (Definition == Registry.end()) return {};
    if (!Definition->second.Multiple)
        for (auto& Pair : Instances)
            if (Pair.second.AppId == Id) { const auto Key = Pair.first; Restore(Key); return {Key, false}; }
    Window Item;
    Item.Id = NextId++; Item.AppId = Id; Item.Options = Definition->second;
    Item.Size = Item.Options.DefaultSize;
    const double Offset = 36 + static_cast<double>((Item.Id - 1) % 8) * 28;
    Item.Position = {Offset, Offset}; Clamp(Item);
    Instances.emplace(Item.Id, Item); Focus(Item.Id); return {Item.Id, true};
}
bool Model::Close(uint64_t Id)
{
    if (!Instances.erase(Id)) return false;
    Order.erase(std::remove(Order.begin(), Order.end(), Id), Order.end());
    if (ActiveId == Id) ActiveId = Order.empty() ? 0 : Order.back();
    return true;
}
bool Model::Focus(uint64_t Id)
{
    auto It = Instances.find(Id);
    if (It == Instances.end() || It->second.Minimized) return false;
    Order.erase(std::remove(Order.begin(), Order.end(), Id), Order.end());
    Order.push_back(Id); ActiveId = Id; return true;
}
bool Model::Minimize(uint64_t Id)
{
    auto It = Instances.find(Id);
    if (It == Instances.end() || !It->second.Options.Minimizable) return false;
    It->second.Minimized = true;
    Order.erase(std::remove(Order.begin(), Order.end(), Id), Order.end());
    if (ActiveId == Id) ActiveId = Order.empty() ? 0 : Order.back();
    return true;
}
bool Model::Restore(uint64_t Id)
{
    auto It = Instances.find(Id); if (It == Instances.end()) return false;
    It->second.Minimized = false; Clamp(It->second); return Focus(Id);
}
bool Model::Move(uint64_t Id, Vec2 Position)
{
    auto It = Instances.find(Id); if (It == Instances.end() || !Finite(Position)) return false;
    It->second.Position = Position; Clamp(It->second); return true;
}
bool Model::Resize(uint64_t Id, Vec2 Size)
{
    auto It = Instances.find(Id);
    if (It == Instances.end() || !It->second.Options.Resizable || !Finite(Size)) return false;
    It->second.Size = Size; Clamp(It->second); return true;
}
bool Model::SetWorkArea(Vec2 Size)
{
    if (!Finite(Size) || Size.X <= 0 || Size.Y <= 0) return false;
    Area = Size; for (auto& Pair : Instances) Clamp(Pair.second); return true;
}
const Window* Model::Find(uint64_t Id) const
{
    auto It = Instances.find(Id); return It == Instances.end() ? nullptr : &It->second;
}
void Model::Clamp(Window& W)
{
    W.Size.X = std::clamp(W.Size.X, std::min(W.Options.MinimumSize.X, Area.X), Area.X);
    W.Size.Y = std::clamp(W.Size.Y, std::min(W.Options.MinimumSize.Y, Area.Y), Area.Y);
    W.Position.X = std::clamp(W.Position.X, 0.0, Area.X - W.Size.X);
    W.Position.Y = std::clamp(W.Position.Y, 0.0, Area.Y - W.Size.Y);
}
}
