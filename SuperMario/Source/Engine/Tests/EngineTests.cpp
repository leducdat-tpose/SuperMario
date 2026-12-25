#include "EngineTests.h"

#include <cstdio>
#include <string>
#include <vector>

#include "Delegate.h"
#include "MathTypes.h"
#include "TimerManager.h"
#include "World.h"

/*
	Engine self-tests, run with:  SuperMario.exe --selftest [--log <file>]
	Only engine code (no window, no Direct3D, no legacy game code). Exit code 0 when all pass.
*/

namespace
{
	int GFailures = 0;
	int GChecks = 0;
	FILE* GOut = nullptr;

	void Check(bool bCondition, const char* Expression, const char* File, int Line)
	{
		GChecks++;
		if (bCondition) return;
		GFailures++;
		fprintf(GOut, "FAIL %s:%d: %s\n", File, Line, Expression);
	}

#define CHECK(Expression) Check((Expression), #Expression, __FILE__, __LINE__)

	// ---------------------------------------------------------------- math

	void TestBox()
	{
		FBox2D A = FBox2D::FromCenter(FVector2D(10, 10), FVector2D(4, 6));
		CHECK(A.Min == FVector2D(8, 7) && A.Max == FVector2D(12, 13));
		CHECK(A.GetCenter() == FVector2D(10, 10));
		CHECK(A.Intersects(FBox2D(FVector2D(11, 12), FVector2D(20, 20))));
		CHECK(!A.Intersects(FBox2D(FVector2D(12, 7), FVector2D(20, 13))));	// touching edge only
		CHECK(A.Contains(FVector2D(8, 13)));
		CHECK(!A.Translated(FVector2D(100, 0)).Intersects(A));
	}

	// ---------------------------------------------------------------- delegates

	struct FCounter
	{
		int Value = 0;
		void Add(int Amount) { Value += Amount; }
	};

	void TestDelegates()
	{
		TDelegate<int(int)> Single;
		CHECK(!Single.IsBound());
		CHECK(!Single.ExecuteIfBound(1));
		Single.Bind([](int X) { return X * 2; });
		CHECK(Single.Execute(21) == 42);

		TMulticastDelegate<void(int)> Multi;
		FCounter A, B;
		Multi.AddMember(&A, &FCounter::Add);
		FDelegateHandle HandleB = Multi.AddMember(&B, &FCounter::Add);
		Multi.Broadcast(3);
		CHECK(A.Value == 3 && B.Value == 3);
		Multi.Remove(HandleB);
		Multi.Broadcast(1);
		CHECK(A.Value == 4 && B.Value == 3);
		Multi.RemoveAll(&A);
		CHECK(!Multi.IsBound());

		// A handler that removes bindings while broadcasting must not break the broadcast.
		int Calls = 0;
		TMulticastDelegate<void()> SelfRemoving;
		FDelegateHandle First;
		First = SelfRemoving.Add([&]() { Calls++; SelfRemoving.Remove(First); });
		SelfRemoving.Add([&]() { Calls++; });
		SelfRemoving.Broadcast();
		SelfRemoving.Broadcast();
		CHECK(Calls == 3);
	}

	// ---------------------------------------------------------------- timers

	void TestTimers()
	{
		FTimerManager Timers;
		int OneShot = 0, Looping = 0;
		FTimerHandle OneShotHandle, LoopHandle;
		Timers.SetTimer(OneShotHandle, [&]() { OneShot++; }, 50.0f);
		Timers.SetTimer(LoopHandle, [&]() { Looping++; }, 16.0f, true);

		for (int i = 0; i < 3; i++) Timers.Tick(16.0f);	// 48 ms
		CHECK(OneShot == 0 && Looping == 3);
		CHECK(Timers.IsTimerActive(OneShotHandle));
		CHECK(Timers.GetTimerRemaining(OneShotHandle) == 2.0f);
		Timers.Tick(16.0f);	// 64 ms
		CHECK(OneShot == 1 && Looping == 4);
		CHECK(!Timers.IsTimerActive(OneShotHandle));

		Timers.ClearTimer(LoopHandle);
		Timers.Tick(100.0f);
		CHECK(Looping == 4 && !LoopHandle.IsValid());

		// SetTimer on a running handle replaces it.
		FTimerHandle Replaced;
		int Fired = 0;
		Timers.SetTimer(Replaced, [&]() { Fired += 1; }, 10.0f);
		Timers.SetTimer(Replaced, [&]() { Fired += 10; }, 10.0f);
		Timers.Tick(10.0f);
		CHECK(Fired == 10);
	}

	// ---------------------------------------------------------------- world and actors

	std::vector<std::string> GEvents;

	class ATestActor : public AActor
	{
	public:
		int Ticks = 0;
		bool bSpawnChildOnFirstTick = false;
		FActorHandle Child;

		void BeginPlay() override { AActor::BeginPlay(); GEvents.push_back("begin " + GetName()); }
		void EndPlay(EEndPlayReason Reason) override { GEvents.push_back("end " + GetName()); AActor::EndPlay(Reason); }
		void Tick(float DeltaMs) override
		{
			Ticks++;
			GEvents.push_back("tick " + GetName());
			if (bSpawnChildOnFirstTick && Ticks == 1)
			{
				ATestActor* Spawned = GetWorld()->SpawnActor<ATestActor>(GetActorLocation() + FVector2D(16, 0));
				Spawned->SetName(GetName() + ".child");
				Child = Spawned->GetHandle();	// not set yet: the child has not entered the world
			}
		}
	};

	class AFollower : public AActor
	{
	public:
		USceneComponent* Probe = nullptr;
		AFollower()
		{
			Probe = CreateComponent<USceneComponent>("Probe");
			Probe->AttachTo(GetRootComponent(), FVector2D(13, 0));
		}
	};

	void TestWorldLifecycle()
	{
		GEvents.clear();
		UWorld World;
		ATestActor* Parent = World.SpawnActor<ATestActor>(FVector2D(100, 50));
		Parent->SetName("parent");
		Parent->bSpawnChildOnFirstTick = true;
		CHECK(!Parent->HasBegunPlay());	// deferred until the next step
		CHECK(World.GetActorCount() == 0);

		World.Tick(16.0f);	// parent enters and ticks, spawns child (enters at end of step)
		CHECK(Parent->HasBegunPlay() && Parent->Ticks == 1);
		CHECK(World.GetActorCount() == 2);
		CHECK(!Parent->Child.IsSet());	// handle was taken before the child entered

		ATestActor* Child = nullptr;
		World.ForEachActor([&](AActor* Actor) { if (Actor != Parent) Child = static_cast<ATestActor*>(Actor); });
		CHECK(Child != nullptr && Child->Ticks == 0 && Child->HasBegunPlay());
		CHECK(Child != nullptr && Child->GetActorLocation() == FVector2D(116, 50));

		FActorHandle ChildHandle = Child->GetHandle();
		CHECK(World.Resolve(ChildHandle) == Child);

		World.Tick(16.0f);
		CHECK(Child->Ticks == 1 && Parent->Ticks == 2);

		// Destroy during a step is deferred to the end of the step.
		Child->Destroy();
		CHECK(World.Resolve(ChildHandle) == nullptr);	// pending kill already stops resolving
		CHECK(World.GetActorCount() == 1);

		// The freed slot is reused with a new serial: the old handle stays dead.
		ATestActor* Reused = World.SpawnActor<ATestActor>();
		Reused->SetName("reused");
		World.Tick(16.0f);
		CHECK(Reused->GetHandle().Index == ChildHandle.Index);
		CHECK(Reused->GetHandle().Serial != ChildHandle.Serial);
		CHECK(World.Resolve(ChildHandle) == nullptr);
		CHECK(World.Resolve(Reused->GetHandle()) == Reused);

		// Order of lifecycle events.
		std::vector<std::string> Expected = {
			"begin parent", "tick parent", "begin parent.child",
			"tick parent", "tick parent.child", "end parent.child",
			"begin reused", "tick parent", "tick reused" };
		CHECK(GEvents == Expected);
		if (GEvents != Expected)
		{
			for (const std::string& Event : GEvents) fprintf(GOut, "  event: %s\n", Event.c_str());
		}

		World.TearDown();
		CHECK(GEvents.back() == "end reused");
	}

	void TestDestroyBeforeEntering()
	{
		GEvents.clear();
		UWorld World;
		ATestActor* Actor = World.SpawnActor<ATestActor>();
		Actor->SetName("never");
		Actor->Destroy();	// outside a step: removed at once, never begins play
		World.Tick(16.0f);
		CHECK(World.GetActorCount() == 0);
		CHECK(GEvents.empty());
	}

	void TestAttachment()
	{
		UWorld World;
		AFollower* Actor = World.SpawnActor<AFollower>(FVector2D(10, 20));
		World.Tick(16.0f);
		CHECK(Actor->Probe->GetWorldLocation() == FVector2D(23, 20));
		Actor->SetActorLocation(FVector2D(50, 60));
		CHECK(Actor->Probe->GetWorldLocation() == FVector2D(63, 60));
		Actor->Probe->AttachTo(nullptr);	// detach keeps the world location
		Actor->SetActorLocation(FVector2D(0, 0));
		CHECK(Actor->Probe->GetWorldLocation() == FVector2D(63, 60));
	}

	void TestWorldTimers()
	{
		UWorld World;
		ATestActor* Actor = World.SpawnActor<ATestActor>();
		World.Tick(16.0f);
		int Fired = 0;
		FTimerHandle Handle;
		World.GetTimerManager().SetTimer(Handle, [&]() { Fired++; }, 32.0f, true, Actor);
		World.Tick(16.0f);
		World.Tick(16.0f);
		CHECK(Fired == 1);
		Actor->Destroy();	// timers owned by a destroyed actor are cleared
		World.Tick(64.0f);
		CHECK(Fired == 1);
	}
}

int RunEngineTests(FILE* Out)
{
	GOut = Out;
	GFailures = 0;
	GChecks = 0;

	TestBox();
	TestDelegates();
	TestTimers();
	TestWorldLifecycle();
	TestDestroyBeforeEntering();
	TestAttachment();
	TestWorldTimers();

	fprintf(GOut, "%s: %d checks, %d failed\n", GFailures == 0 ? "PASS" : "FAIL", GChecks, GFailures);
	return GFailures == 0 ? 0 : 1;
}
