#pragma once

#include "CoreMinimal.h"
#include "FactoryCapabilities.h"
#include "Subsystems/WorldSubsystem.h"
#include "FactorySoundPlayback.generated.h"

class AFGBuildableFactory;
class UAudioComponent;
class USoundBase;

USTRUCT(BlueprintType)
struct FACTORYSOUNDS_API FFactorySoundVariant
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Locale;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<USoundBase> Sound;
};

USTRUCT(BlueprintType)
struct FACTORYSOUNDS_API FFactorySoundCue
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName EventId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FFactorySoundVariant> Variants;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Gain = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float CooldownSeconds = 0.f;
};

USTRUCT(BlueprintType)
struct FACTORYSOUNDS_API FFactoryMachineSoundSet
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSubclassOf<AFGBuildableFactory> Machine;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<USoundBase> Start;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<USoundBase> Run;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<USoundBase> Stop;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Range = 1600.f;
};

UCLASS()
class FACTORYSOUNDS_API UFactorySoundPlayback : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual void OnWorldBeginPlay(UWorld& World) override;
    virtual void Deinitialize() override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;

    UFUNCTION(BlueprintCallable, Category = "Factory Sounds")
    bool AddCue(const FFactorySoundCue& Cue);
    UFUNCTION(BlueprintCallable, Category = "Factory Sounds")
    bool AddMachineSound(const FFactoryMachineSoundSet& Set);
    UFUNCTION(BlueprintCallable, Category = "Factory Sounds")
    bool PlayCommitted(const FFactoryCommittedEvent& Event);
    UFUNCTION(BlueprintCallable, Category = "Factory Sounds")
    void SetLocalOptions(bool Enabled, float Gain, bool Muted, bool Captions);
    void RunLocalCommand(const TArray<FString>& Arguments);
    UAudioComponent* CreateLocalVoice(APlayerController* Player, USoundBase* Sound, float Gain) const;

private:
    UAudioComponent* PlayMachine(AFGBuildableFactory* Machine, USoundBase* Sound, float Gain);
    void StopMachine(bool PlayTail);
    void StopCue();
    UPROPERTY(Transient) TMap<FName, FFactorySoundCue> Cues;
    UPROPERTY(Transient) TMap<TSubclassOf<AFGBuildableFactory>, FFactoryMachineSoundSet> MachineSounds;
    UPROPERTY(Transient) TObjectPtr<UAudioComponent> RunVoice;
    UPROPERTY(Transient) TObjectPtr<UAudioComponent> TransitionVoice;
    UPROPERTY(Transient) TObjectPtr<UAudioComponent> CueVoice;
    TWeakObjectPtr<AFGBuildableFactory> ActiveMachine;
    TMap<FString, double> Played;
    TMap<FName, double> CueTimes;
    float UntilPoll = 0.f;
    float Gain = 0.5f;
    bool MachineAudio = false;
    bool Muted = false;
    bool Captions = true;
};
