#include "Demo/DesktopDemoData.h"
FDesktopComputerData& UDesktopDemoDataProvider::EnsureComputer(FName Id)
{
    if (auto* Existing=Computers.Find(Id)) return *Existing;
    FDesktopComputerData Data;
    auto Add=[&Data](FName Key,const TCHAR* Sender,const TCHAR* Subject,const TCHAR* Body)
    { FDesktopEmail M; M.Id=Key; M.Sender=FText::FromString(Sender); M.Subject=FText::FromString(Subject); M.Body=FText::FromString(Body); Data.Emails.Add(M); };
    Add("welcome",TEXT("IT Services"),TEXT("Your new workstation"),TEXT("Welcome. Email and Notes are independent applications.\n\nOpen both, drag their title bars, and click either window to bring it forward. Minimize keeps an app running; the taskbar restores it."));
    Add("meeting",TEXT("Office Administration"),TEXT("Office briefing"),TEXT("The office briefing starts at 09:30 in the meeting room.\n\nPlease keep your workstation notes up to date."));
    Add("framework",TEXT("Desktop Team"),TEXT("Adding an application"),TEXT("Create a widget derived from DesktopApplication, give it an application definition, and register that definition in the computer profile.\n\nThe base supplies all shared window behavior."));
    Data.Notes=FText::FromString(TEXT("Notes for ")+Id.ToString()+TEXT("\n\nYour edits are saved in memory for this computer.\nTry minimizing or closing and reopening this app."));
    return Computers.Add(Id,MoveTemp(Data));
}
TArray<FDesktopEmail> UDesktopDemoDataProvider::GetEmails(FName Id) { return EnsureComputer(Id).Emails; }
void UDesktopDemoDataProvider::MarkEmailRead(FName Computer,FName Id)
{
    for (auto& M : EnsureComputer(Computer).Emails) if (M.Id==Id && !M.bRead)
    { M.bRead=true; OnDataChanged.Broadcast(Computer); return; }
}
FText UDesktopDemoDataProvider::GetNotes(FName Id) { return EnsureComputer(Id).Notes; }
void UDesktopDemoDataProvider::SetNotes(FName Id,const FText& Text)
{
    auto& Data=EnsureComputer(Id); if (Data.Notes.EqualTo(Text)) return;
    Data.Notes=Text; OnDataChanged.Broadcast(Id);
}
