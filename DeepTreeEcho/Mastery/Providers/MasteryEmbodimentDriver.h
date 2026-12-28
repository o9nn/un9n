// MasteryEmbodimentDriver.h
// Everything the per-tick mastery component decides, with no engine in it.
//
// UMasteryEmbodimentComponent (Source/DeepTreeEcho/) is deliberately thin: it finds the provider
// components on its actor, takes their snapshots, and calls Tick() here. Every decision with a
// way to be wrong lives in this file, so it is tested by Tests/StandaloneMasteryEmbodimentDriver.cpp
// rather than trusted to a UE build this repo's CI cannot run:
//
//   - when to poll providers (a fixed interval, not every frame, and always on the first tick);
//   - how the cached signal AGES between polls and after providers disappear;
//   - external readings from producers the engine module cannot see, each aged since it arrived;
//   - smoothing the pose, ticking the body driver every frame, and routing reaction cues.
//
// THE FAILURE THIS PREVENTS
//
// A component that aggregates once and then reuses the result has frozen the signal's
// TimeSinceLastEvidence at the moment of the poll. If the provider then goes quiet - the match
// ends, the component is removed, the game pauses training - the cached reading keeps its full
// trust forever, and the avatar goes on carrying herself like the expert she was ten minutes ago.
// That is "unknown is not excellence" failing on the time axis instead of the value axis. So the
// cached signal ages by every tick's DeltaTime, and the binding's own staleness rule (full trust
// for 5 s, none by 60 s) takes it back to the unmeasured pose.

#pragma once

#include "CoreMinimal.h"
#include "../MasterySignal.h"
#include "../MasteryEmbodimentPose.h"
#include "../MasteryPersonaProfile.h"
#include "../MasteryEmbodimentBinding.h"
#include "../Backends/MasteryBackendBody.h"
#include "MasteryProviderAdapters.h"

struct FMasteryEmbodimentDriverConfig
{
    /** Seconds between provider polls. Snapshots copy skill tables, so not every frame. */
    float ProviderPollInterval = 0.25f;

    /** Pose smoothing half-life, passed to MasteryEmbodimentBinding::EvaluateSmoothed. */
    float SmoothingHalfLife = 0.25f;

    /** Seed for the body driver's fidget / saccade / blink randomness. */
    uint32 BodySeed = 0x9E3779B9u;
};

class FMasteryEmbodimentDriver
{
public:
    explicit FMasteryEmbodimentDriver(const FMasteryEmbodimentDriverConfig& InConfig = FMasteryEmbodimentDriverConfig())
        : Config(InConfig), Body(InConfig.BodySeed)
    {
    }

    void SetPersona(const FMasteryPersonaProfile& InPersona) { Persona = InPersona; }
    const FMasteryPersonaProfile& GetPersona() const { return Persona; }
    void SetConfig(const FMasteryEmbodimentDriverConfig& InConfig) { Config = InConfig; }
    const FMasteryEmbodimentDriverConfig& GetConfig() const { return Config; }

    /**
     * True when the tick about to run (lasting DeltaTime) should take fresh provider snapshots.
     * The first tick always polls, so a freshly spawned character does not spend a poll interval
     * rendering a stale default.
     *
     * The coming frame's DeltaTime counts toward the interval. Without it the polling frame itself
     * went uncounted and a 0.25 s interval at 60 fps polled every 16 frames, not 15. The small
     * tolerance absorbs float drift from summing many 1/60 s steps.
     */
    bool ShouldPoll(float DeltaTime) const
    {
        return !bEverPolled || SinceLastPoll + DeltaTime >= Config.ProviderPollInterval - 1.0e-4f;
    }

    /**
     * A reading from a producer the caller cannot snapshot itself (e.g. a component outside the
     * engine module). Replaces any earlier reading from the same Source, and ages from now on.
     */
    void SetExternalReading(const FString& Source, const FMasterySignal& Signal)
    {
        for (int32 i = 0; i < External.Num(); ++i)
        {
            if (External[i].Source == Source) { External[i].Signal = Signal; External[i].Age = 0.0f; return; }
        }
        FExternal E;
        E.Source = Source;
        E.Signal = Signal;
        External.Add(E);
    }

    void ClearExternalReading(const FString& Source)
    {
        TArray<FExternal> Kept;
        for (int32 i = 0; i < External.Num(); ++i)
        {
            if (!(External[i].Source == Source)) Kept.Add(External[i]);
        }
        External = Kept;
    }

    /**
     * Advance one frame.
     *
     * Polled: the readings the caller sampled from its providers this tick, or nullptr on a tick
     * where ShouldPoll() was false. An EMPTY array is a real poll that found no providers, and it
     * correctly drops the cached signal to "nothing measured".
     */
    void Tick(float DeltaTime, const TArray<FMasterySignal>* Polled)
    {
        const float Dt = DeltaTime > 0.0f ? DeltaTime : 0.0f;

        for (int32 i = 0; i < External.Num(); ++i) External[i].Age += Dt;

        if (Polled != nullptr)
        {
            TArray<FMasterySignal> Readings = *Polled;
            for (int32 i = 0; i < External.Num(); ++i)
            {
                // An external reading is as old as it was when submitted, plus the time since.
                FMasterySignal S = External[i].Signal;
                S.TimeSinceLastEvidence += External[i].Age;
                Readings.Add(S);
            }
            Last = MasteryProviders::Aggregate(Readings);
            bEverPolled = true;
            SinceLastPoll = 0.0f;
        }
        else
        {
            // Between polls the cached reading gets older, exactly as the evidence behind it does.
            Last.Signal.TimeSinceLastEvidence += Dt;
            SinceLastPoll += Dt;
        }

        Pose = MasteryEmbodimentBinding::EvaluateSmoothed(Last.Signal, Persona, BindingState, Dt,
                                                          Config.SmoothingHalfLife);
        Frame = Body.Tick(Pose, Dt);
    }

    /** Something happened the body should answer (see MasteryBackendBody::FDriver::React). */
    void React(float Magnitude) { Body.React(Magnitude, Pose); }

    const FMasteryEmbodimentPose& GetPose() const { return Pose; }
    const FBodyMotionFrame& GetBodyFrame() const { return Frame; }
    const MasteryProviders::FAggregate& GetAggregate() const { return Last; }
    const FMasterySignal& GetSignal() const { return Last.Signal; }
    float GetSignalTrust() const { return Last.Signal.GetSignalTrust(); }
    int32 NumExternalReadings() const { return External.Num(); }
    const MasteryBackendBody::FDriver& GetBodyDriver() const { return Body; }

private:
    struct FExternal
    {
        FString Source;
        FMasterySignal Signal;
        float Age = 0.0f;
    };

    FMasteryEmbodimentDriverConfig Config;
    FMasteryPersonaProfile Persona;
    FMasteryBindingState BindingState;
    MasteryBackendBody::FDriver Body;
    MasteryProviders::FAggregate Last;
    FMasteryEmbodimentPose Pose = FMasteryEmbodimentPose::Neutral();
    FBodyMotionFrame Frame;
    TArray<FExternal> External;
    float SinceLastPoll = 0.0f;
    bool bEverPolled = false;
};
