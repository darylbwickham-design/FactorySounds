#include "FactorySoundPlayback.h"
#include "FactorySoundWorldModule.h"
#include "FactoryWorldPlan.h"
#include "FactorySettings.h"
#include "Buildables/FGBuildableFactory.h"
#include "Components/AudioComponent.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/Culture.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Containers/UnrealString.h"
#include "Modules/ModuleManager.h"
#include "Sound/SoundBase.h"
#include "GameFramework/PlayerController.h"

namespace
{
    constexpr TCHAR Section[] = TEXT("FactorySounds.Local");
}

void UFactorySoundPlayback::OnWorldBeginPlay(UWorld& World)
{
    Super::OnWorldBeginPlay(World);
    if (World.GetNetMode() == NM_DedicatedServer || !World.IsGameWorld()) return;
    auto* Plan=World.GetSubsystem<UFactoryWorldPlan>();
    if (!Plan || !Plan->HasApplied()) return;
    Plan->OnCommitted.AddWeakLambda(this,[this](const FFactoryCommittedEvent& Event) { PlayCommitted(Event); });
    if (GConfig)
    {
        GConfig->GetBool(Section, TEXT("MachineAudio"), MachineAudio, GGameUserSettingsIni);
        GConfig->GetBool(Section, TEXT("Muted"), Muted, GGameUserSettingsIni);
        GConfig->GetBool(Section, TEXT("Captions"), Captions, GGameUserSettingsIni);
        GConfig->GetFloat(Section, TEXT("Gain"), Gain, GGameUserSettingsIni);
        Gain = FMath::IsFinite(Gain) ? FMath::Clamp(Gain, 0.f, 1.f) : .5f;
    }
    if (auto* Settings = World.GetSubsystem<UFactorySettings>())
    {
        const auto NewField = [](FName Id, const TCHAR* Label, const TCHAR* Help, const TCHAR* Default)
        {
            FFactorySetting Field;
            Field.Id = Id;
            Field.Section = TEXT("Sounds");
            Field.Label = Label;
            Field.Help = Help;
            Field.Default = Default;
            Field.Scope = EFactorySettingScope::Local;
            return Field;
        };
        const auto Register = [Settings](FFactorySetting Field)
        {
            Field.Restore = [Write = Field.Write](const FString& Prior) { FString Error; Write(Prior, Error); };
            Settings->Add(MoveTemp(Field));
        };
        auto Machines = NewField(TEXT("FactorySounds.MachineAudio"), TEXT("Machine sound set"),
            TEXT("Use registered Factory Sounds audio on supported equipment."), TEXT("false"));
        Machines.Read = [this] { return MachineAudio ? FString(TEXT("true")) : FString(TEXT("false")); };
        Machines.Write = [this](const FString& Value, FString&) { SetLocalOptions(Value == TEXT("true"), Gain, Muted, Captions); return true; };
        Register(MoveTemp(Machines));
        auto Mute = NewField(TEXT("FactorySounds.Muted"), TEXT("Mute added audio"),
            TEXT("Silence Factory Sounds on this machine."), TEXT("false"));
        Mute.Read = [this] { return Muted ? FString(TEXT("true")) : FString(TEXT("false")); };
        Mute.Write = [this](const FString& Value, FString&) { SetLocalOptions(MachineAudio, Gain, Value == TEXT("true"), Captions); return true; };
        Register(MoveTemp(Mute));
        auto Caption = NewField(TEXT("FactorySounds.Captions"), TEXT("Event captions"),
            TEXT("Show captions for committed events on this machine."), TEXT("true"));
        Caption.Read = [this] { return Captions ? FString(TEXT("true")) : FString(TEXT("false")); };
        Caption.Write = [this](const FString& Value, FString&) { SetLocalOptions(MachineAudio, Gain, Muted, Value == TEXT("true")); return true; };
        Register(MoveTemp(Caption));
        auto Volume = NewField(TEXT("FactorySounds.Gain"), TEXT("Sound volume"), TEXT("Volume from 0 to 1."), TEXT("0.5"));
        Volume.Type = EFactorySettingType::Number;
        Volume.Read = [this] { return FString::SanitizeFloat(Gain); };
        Volume.Write = [this](const FString& Value, FString&) { SetLocalOptions(MachineAudio, FCString::Atof(*Value), Muted, Captions); return true; };
        Register(MoveTemp(Volume));
    }
}

TStatId UFactorySoundPlayback::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UFactorySoundPlayback, STATGROUP_Tickables);
}

bool UFactorySoundPlayback::AddCue(const FFactorySoundCue& Cue)
{
    if (Cue.EventId.IsNone() || Cue.Variants.IsEmpty() || Cues.Contains(Cue.EventId) ||
        !FMath::IsFinite(Cue.Gain) || Cue.Gain < 0.f || Cue.Gain > 2.f ||
        !FMath::IsFinite(Cue.CooldownSeconds) || Cue.CooldownSeconds < 0.f) return false;
    TSet<FName> Locales;
    for (const auto& Variant : Cue.Variants)
    {
        const FName Locale(*Variant.Locale);
        if (Variant.Sound.IsNull() || Locales.Contains(Locale)) return false;
        Locales.Add(Locale);
    }
    Cues.Add(Cue.EventId, Cue);
    return true;
}

bool UFactorySoundPlayback::AddMachineSound(const FFactoryMachineSoundSet& Set)
{
    if (!Set.Machine || MachineSounds.Contains(Set.Machine) || Set.Run.IsNull() ||
        !FMath::IsFinite(Set.Range) || Set.Range <= 0.f || Set.Range > 10000.f) return false;
    MachineSounds.Add(Set.Machine, Set);
    return true;
}

UAudioComponent* UFactorySoundPlayback::CreateLocalVoice(APlayerController* Player, USoundBase* Sound, float VoiceGain) const
{
    if (!IsValid(Player) || !Sound || !Player->IsLocalController() || Player->GetWorld() != GetWorld() ||
        GetWorld()->GetNetMode() == NM_DedicatedServer || Muted || VoiceGain <= 0.f) return nullptr;
    auto* Voice = UGameplayStatics::CreateSound2D(Player, Sound, VoiceGain);
    if (Voice) Voice->bSuppressSubtitles = !Captions;
    return Voice;
}

bool UFactorySoundPlayback::PlayCommitted(const FFactoryCommittedEvent& Event)
{
    const auto* Cue = Cues.Find(Event.Id);
    if (!Cue || Event.SchemaVersion != 1 || !Event.Source.IsValid() || !Event.Transaction.IsValid() ||
        !GetWorld() || GetWorld()->GetNetMode() == NM_DedicatedServer) return false;
    const double Now = GetWorld()->GetTimeSeconds();
    const FString Key = Event.Source.ToString() + Event.Transaction.ToString() + Event.Id.ToString();
    for (auto It = Played.CreateIterator(); It; ++It)
        if (It.Value() + 300. < Now) It.RemoveCurrent();
    if (Played.Contains(Key) || Played.Num() >= 1024) return false;
    Played.Add(Key, Now);
    if (const auto* Last = CueTimes.Find(Event.Id); Last && *Last + Cue->CooldownSeconds > Now) return false;
    const FString Locale = FInternationalization::Get().GetCurrentCulture()->GetName();
    const FString Language = FInternationalization::Get().GetCurrentCulture()->GetTwoLetterISOLanguageName();
    const FFactorySoundVariant* Chosen = nullptr;
    for (const auto& Variant : Cue->Variants)
        if (Variant.Locale.Equals(Locale)) { Chosen = &Variant; break; }
    if (!Chosen) Chosen = Cue->Variants.FindByPredicate([&](const auto& Variant) { return Variant.Locale.Equals(Language); });
    if (!Chosen) Chosen = Cue->Variants.FindByPredicate([](const auto& Variant) { return Variant.Locale.IsEmpty(); });
    if (!Chosen || Muted || Gain == 0.f) return false;
    auto* Voice = CreateLocalVoice(GetWorld()->GetFirstPlayerController(), Chosen->Sound.LoadSynchronous(), Gain * Cue->Gain);
    if (!Voice) return false;
    StopCue();
    CueVoice = Voice;
    CueTimes.Add(Event.Id, Now);
    CueVoice->Play();
    return true;
}

UAudioComponent* UFactorySoundPlayback::PlayMachine(AFGBuildableFactory* Machine, USoundBase* Sound, float Strength)
{
    if (!IsValid(Machine) || !Machine->GetRootComponent() || !Sound || Muted || Strength <= 0.f) return nullptr;
    auto* Voice = NewObject<UAudioComponent>(Machine);
    Voice->bAutoActivate = false;
    Voice->bAutoDestroy = true;
    Voice->bSuppressSubtitles = !Captions;
    Voice->SetupAttachment(Machine->GetRootComponent());
    Voice->SetSound(Sound);
    Voice->SetVolumeMultiplier(Strength);
    Voice->RegisterComponent();
    Voice->Play();
    return Voice;
}

void UFactorySoundPlayback::StopMachine(bool PlayTail)
{
    if (IsValid(RunVoice)) RunVoice->Stop();
    if (IsValid(TransitionVoice)) TransitionVoice->Stop();
    RunVoice = TransitionVoice = nullptr;
    if (auto* Machine = ActiveMachine.Get(); PlayTail && Machine)
        if (const auto* Set = MachineSounds.Find(Machine->GetClass()))
            TransitionVoice = PlayMachine(Machine, Set->Stop.LoadSynchronous(), Gain);
    ActiveMachine.Reset();
}

void UFactorySoundPlayback::StopCue()
{
    if (IsValid(CueVoice)) CueVoice->Stop();
    CueVoice = nullptr;
}

void UFactorySoundPlayback::Tick(float DeltaTime)
{
    auto* World = GetWorld();
    if (!World || !World->IsGameWorld() || World->GetNetMode() == NM_DedicatedServer ||
        !MachineAudio || Muted || Gain <= 0.f) return;
    UntilPoll -= DeltaTime;
    if (UntilPoll > 0.f) return;
    UntilPoll = .35f;
    auto* Player = World->GetFirstPlayerController();
    if (!Player || !Player->IsLocalController() || !Player->GetPawn()) return;
    if (MachineSounds.IsEmpty())
    {
        FFactoryMachineSoundSet Set;
        Set.Machine = LoadClass<AFGBuildableFactory>(nullptr,
            TEXT("/Game/FactoryGame/Buildable/Factory/ConstructorMk1/Build_ConstructorMk1.Build_ConstructorMk1_C"));
        Set.Start = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/FactorySounds/Audio/ConstructorStart.ConstructorStart")));
        Set.Run = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/FactorySounds/Audio/ConstructorRun.ConstructorRun")));
        Set.Stop = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/FactorySounds/Audio/ConstructorStop.ConstructorStop")));
        if (!AddMachineSound(Set)) { MachineAudio = false; return; }
    }
    const FVector Origin = Player->GetPawn()->GetActorLocation();
    AFGBuildableFactory* Nearest = nullptr;
    const FFactoryMachineSoundSet* SoundSet = nullptr;
    double Closest = TNumericLimits<double>::Max();
    for (TActorIterator<AFGBuildableFactory> It(World); It; ++It)
    {
        const auto* Set = MachineSounds.Find(It->GetClass());
        if (!Set || !It->IsProducing()) continue;
        const double Distance = FVector::DistSquared(Origin, It->GetActorLocation());
        if (Distance >= Closest || Distance >= FMath::Square(Set->Range)) continue;
        Closest = Distance;
        Nearest = *It;
        SoundSet = Set;
    }
    if (!Nearest)
    {
        if (ActiveMachine.IsValid() || IsValid(RunVoice)) StopMachine(true);
        return;
    }
    const float Strength = Gain * FMath::Square(1.f - static_cast<float>(FMath::Sqrt(Closest)) / SoundSet->Range);
    if (Nearest != ActiveMachine.Get())
    {
        StopMachine(false);
        ActiveMachine = Nearest;
        TransitionVoice = PlayMachine(Nearest, SoundSet->Start.LoadSynchronous(), Strength);
        RunVoice = PlayMachine(Nearest, SoundSet->Run.LoadSynchronous(), Strength);
    }
    else if (IsValid(RunVoice)) RunVoice->SetVolumeMultiplier(Strength);
}

void UFactorySoundPlayback::SetLocalOptions(bool Enabled, float NewGain, bool NewMuted, bool NewCaptions)
{
    if (!GetWorld() || GetWorld()->GetNetMode() == NM_DedicatedServer || !FMath::IsFinite(NewGain)) return;
    MachineAudio = Enabled;
    Gain = FMath::Clamp(NewGain, 0.f, 1.f);
    Muted = NewMuted;
    Captions = NewCaptions;
    if (!MachineAudio || Muted || Gain == 0.f) StopMachine(false);
    if (Muted || Gain == 0.f) StopCue();
    if (GConfig)
    {
        GConfig->SetBool(Section, TEXT("MachineAudio"), MachineAudio, GGameUserSettingsIni);
        GConfig->SetBool(Section, TEXT("Muted"), Muted, GGameUserSettingsIni);
        GConfig->SetBool(Section, TEXT("Captions"), Captions, GGameUserSettingsIni);
        GConfig->SetFloat(Section, TEXT("Gain"), Gain, GGameUserSettingsIni);
        GConfig->Flush(false, GGameUserSettingsIni);
    }
}

void UFactorySoundPlayback::RunLocalCommand(const TArray<FString>& Arguments)
{
    if (Arguments.IsEmpty() || (Arguments.Num() == 1 && Arguments[0] == TEXT("settings")))
    {
        UFactorySettings::Open(UGameplayStatics::GetPlayerController(this, 0), TEXT("Sounds"));
        return;
    }
    const auto& Action = Arguments[0];
    if (Action == TEXT("enable")) SetLocalOptions(true, Gain, Muted, Captions);
    else if (Action == TEXT("stock")) SetLocalOptions(false, Gain, Muted, Captions);
    else if (Action == TEXT("mute") || Action == TEXT("unmute"))
        SetLocalOptions(MachineAudio, Gain, Action == TEXT("mute"), Captions);
    else if (Action == TEXT("volume") && Arguments.Num() == 2)
    {
        float Volume;
        if (LexTryParseString(Volume, *Arguments[1])) SetLocalOptions(MachineAudio, Volume, Muted, Captions);
    }
    else if (Action == TEXT("captions") && Arguments.Num() == 2 &&
             (Arguments[1] == TEXT("on") || Arguments[1] == TEXT("off")))
        SetLocalOptions(MachineAudio, Gain, Muted, Arguments[1] == TEXT("on"));
}

void UFactorySoundPlayback::Deinitialize()
{
    if (auto* Plan=GetWorld()->GetSubsystem<UFactoryWorldPlan>()) Plan->OnCommitted.RemoveAll(this);
    StopMachine(false);
    StopCue();
    Super::Deinitialize();
}

void UFactorySoundWorldModule::DispatchLifecycleEvent(ELifecyclePhase Phase)
{
    auto* Plan=GetWorld()->GetSubsystem<UFactoryWorldPlan>();
    FString Error;
    if (Plan && Phase==ELifecyclePhase::CONSTRUCTION)
        Plan->RegisterProvider(UFactoryWorldPlan::NativeProvider(GetOwnerModReference(),TEXT("FactorySounds.Cues")),Error);
    if (Plan && Phase==ELifecyclePhase::INITIALIZATION && Plan->Freeze(UFactoryWorldPlan::StartupSelection(),Error))
        Plan->Apply(nullptr,Error);
    if (!Error.IsEmpty()) UE_LOG(LogTemp,Error,TEXT("Factory Sounds world plan: %s"),*Error);
    Super::DispatchLifecycleEvent(Phase);
}

void UFactorySoundGameInstanceModule::DispatchLifecycleEvent(ELifecyclePhase Phase)
{
    Super::DispatchLifecycleEvent(Phase);
    if (Phase == ELifecyclePhase::CONSTRUCTION) UFactorySettings::RegisterTransport(GetGameInstance());
}

namespace
{
    FAutoConsoleCommandWithWorldAndArgs SoundCommand(TEXT("FactorySounds"),
        TEXT("FactorySounds settings | enable | stock | mute | unmute | volume <0..1> | captions on|off"),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Arguments, UWorld* World)
        {
            if (World)
                if (auto* Playback = World->GetSubsystem<UFactorySoundPlayback>()) Playback->RunLocalCommand(Arguments);
        }));
}

IMPLEMENT_MODULE(FDefaultModuleImpl, FactorySounds)
