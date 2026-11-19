#include "DesktopWindowModel.h"
#include <cmath>
#include <iostream>
#include <limits>
using namespace DesktopUIModel;
int Failures = 0, Checks = 0;
void Expect(bool Value, const char* Message)
{
    ++Checks;
    if (!Value) { ++Failures; std::cerr << "FAIL: " << Message << '\n'; }
}
int main()
{
    Model M;
    Expect(!M.Open("missing").Id, "unregistered apps cannot launch");
    Expect(!M.Register("", {}), "empty app ID rejected");
    Expect(M.Register("email", {}), "email registered");
    Expect(!M.Register("email", {}), "duplicate ID rejected");
    Config Invalid; Invalid.MinimumSize.X = -1;
    Expect(!M.Register("invalid", Invalid), "negative minimum rejected");
    Config Notes; Notes.Multiple = true;
    Expect(M.Register("notes", Notes), "notes registered");
    auto Email = M.Open("email"), Note = M.Open("notes"), Note2 = M.Open("notes");
    Expect(Email.Created && Note.Created && Note2.Created && Email.Id != Note.Id && Note.Id != Note2.Id,
           "independent instances get unique IDs");
    Expect(M.Windows().size() == 3, "three simultaneous windows retained");
    Expect(M.Open("email").Id == Email.Id && !M.Open("email").Created, "single instance reused");
    Expect(M.Active() == Email.Id, "reopening single instance focuses it");
    Expect(M.Minimize(Email.Id) && M.Find(Email.Id) && M.Find(Email.Id)->Minimized,
           "minimize retains instance");
    Expect(M.Active() == Note2.Id && M.Stacking().size() == 2, "minimize activates previous window");
    Expect(M.Open("email").Id == Email.Id && M.Active() == Email.Id &&
           M.Find(Email.Id) && !M.Find(Email.Id)->Minimized, "launching minimized single instance restores it");
    Expect(M.Focus(Note.Id) && M.Stacking().back() == Note.Id, "focus changes stacking centrally");
    Expect(M.Focus(Note.Id) && M.Stacking().size() == 3, "repeated focus never duplicates stack entries");
    Expect(M.SetWorkArea({800, 600}) && M.Resize(Note.Id, {100, 100}) &&
           M.Find(Note.Id) && M.Find(Note.Id)->Size.X == 320 && M.Find(Note.Id)->Size.Y == 220,
           "resize enforces minimum dimensions");
    Expect(M.Move(Note.Id, {9999, -100}) && M.Find(Note.Id) &&
           M.Find(Note.Id)->Position.X == 480 && M.Find(Note.Id)->Position.Y == 0,
           "move keeps entire window accessible");
    Expect(!M.Resize(Note.Id, {std::numeric_limits<double>::quiet_NaN(), 50}), "NaN resize rejected");
    Expect(!M.Move(Note.Id, {0, std::numeric_limits<double>::infinity()}), "infinite move rejected");
    Expect(!M.SetWorkArea({0, 0}) && M.WorkArea().X == 800, "zero layout preserves last valid area");
    Expect(M.SetWorkArea({180, 100}) && M.Find(Note.Id) && M.Find(Note.Id)->Size.X == 180 &&
           M.Find(Note.Id)->Size.Y == 100 && M.Find(Note.Id)->Position.X == 0,
           "tiny work area overrides minimum to keep controls reachable");
    Expect(M.Close(Note.Id) && !M.Find(Note.Id) && M.Active() == Email.Id, "close releases record and focuses next");
    Expect(!M.Close(Note.Id), "repeated close is harmless");
    Config Locked; Locked.Resizable = false; Locked.Minimizable = false;
    M.Register("locked", Locked); auto Fixed = M.Open("locked");
    Expect(!M.Resize(Fixed.Id, {500, 400}) && !M.Minimize(Fixed.Id), "window capabilities enforced");
    M.Close(Email.Id); auto Reopened = M.Open("email");
    Expect(Reopened.Created && Reopened.Id != Email.Id, "close then reopen creates new instance");
    Expect(!M.Focus(999999) && !M.Move(999999, {0, 0}), "stale handles rejected");
    std::cout << Checks << " checks, " << Failures << " failures\n";
    return Failures ? 1 : 0;
}
