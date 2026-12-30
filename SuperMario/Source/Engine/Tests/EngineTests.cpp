#include "EngineTests.h"

#include <cstdio>
#include <string>
#include <vector>

#include "BoxComponent.h"
#include "Controller.h"
#include "Delegate.h"
#include "InputConfig.h"
#include "InputKeys.h"
#include "InputMap.h"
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

	// UBoxComponent's box must be the legacy GetBoundingBox box, bit for bit, also for odd sizes
	// (the legacy half size is an integer division) and fractional centres.
	void TestLegacyBox()
	{
		const int Sizes[][2] = { { 10, 16 }, { 13, 7 }, { 19, 23 }, { 15, 15 }, { 14, 24 } };
		const float Centers[][2] = { { 100.0f, 50.0f }, { 160.518f, 400.6f }, { 37.3333f, 301.1f } };
		for (const auto& Size : Sizes)
		{
			for (const auto& C : Centers)
			{
				UBoxComponent Box;
				Box.BoxSize = FVector2D((float)Size[0], (float)Size[1]);
				Box.SetWorldLocation(FVector2D(C[0], C[1]));
				FBox2D B = Box.GetCollisionBox();
				// The legacy formula, as written in CGoomba/CMario::GetBoundingBox.
				float x = C[0], y = C[1];
				int W = Size[0], H = Size[1];
				float l = x - W / 2, t = y - H / 2, r = l + W, b = t + H;
				CHECK(B.Min.X == l && B.Min.Y == t && B.Max.X == r && B.Max.Y == b);
			}
		}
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
		bool ChildResolvedAtSpawn = false;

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
				Child = Spawned->GetHandle();	// valid at once, before the child enters the world
				ChildResolvedAtSpawn = GetWorld()->Resolve(Child) == Spawned;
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
		CHECK(Parent->ChildResolvedAtSpawn);	// handle taken before the child entered still resolves

		ATestActor* Child = nullptr;
		World.ForEachActor([&](AActor* Actor) { if (Actor != Parent) Child = static_cast<ATestActor*>(Actor); });
		CHECK(Child != nullptr && Child->Ticks == 0 && Child->HasBegunPlay());
		CHECK(Child != nullptr && Child->GetActorLocation() == FVector2D(116, 50));

		FActorHandle ChildHandle = Child->GetHandle();
		CHECK(World.Resolve(ChildHandle) == Child);

		World.Tick(16.0f);
		CHECK(Child->Ticks == 1 && Parent->Ticks == 2);

		// Destroy is deferred to the next step boundary; pending kill already stops resolving.
		Child->Destroy();
		CHECK(World.Resolve(ChildHandle) == nullptr);
		CHECK(World.GetActorCount() == 1);
		CHECK(Child->Ticks == 1);	// the pointer is still valid until the boundary
		World.FlushPending();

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

	// ---------------------------------------------------------------- review #9 cases

	class ASelfDestroying : public AActor
	{
	public:
		void BeginPlay() override { AActor::BeginPlay(); GEvents.push_back("begin self"); Destroy(); }
		void EndPlay(EEndPlayReason Reason) override { GEvents.push_back("end self"); AActor::EndPlay(Reason); }
	};

	class ADestroysOther : public AActor
	{
	public:
		AActor* Other = nullptr;
		void BeginPlay() override { AActor::BeginPlay(); if (Other) Other->Destroy(); }
	};

	class URecordingComponent : public USceneComponent
	{
	public:
		bool bBegan = false;
		bool* EndedFlag = nullptr;	// owned by the test: the component is freed with its actor
		void BeginPlay() override { bBegan = true; }
		void EndPlay(EEndPlayReason) override { if (EndedFlag) *EndedFlag = true; }
	};

	class USpawnsComponentOnRegister : public UActorComponent
	{
	public:
		int Registers = 0;
		void OnRegister() override
		{
			Registers++;
			if (Registers == 1) GetOwner()->CreateComponent<URecordingComponent>("Late");
		}
	};

	class AForgetsSuper : public AActor
	{
	public:
		URecordingComponent* Recorder = nullptr;
		AForgetsSuper() { Recorder = CreateComponent<URecordingComponent>("Recorder"); }
		void BeginPlay() override {}	// does not call AActor::BeginPlay
		void EndPlay(EEndPlayReason) override {}	// does not call AActor::EndPlay
	};

	void TestDeferredDestroyCases()
	{
		GEvents.clear();
		UWorld World;

		// Destroy() inside BeginPlay: the actor finishes BeginPlay, then ends and is freed.
		ASelfDestroying* Self = World.SpawnActor<ASelfDestroying>();
		FActorHandle SelfHandle = Self->GetHandle();
		World.Tick(16.0f);
		CHECK(World.Resolve(SelfHandle) == nullptr);
		CHECK((GEvents == std::vector<std::string>{ "begin self", "end self" }));

		// A pending actor destroyed by another one's BeginPlay never begins play.
		ADestroysOther* Destroyer = World.SpawnActor<ADestroysOther>();
		ATestActor* Victim = World.SpawnActor<ATestActor>();
		Victim->SetName("victim");
		Destroyer->Other = Victim;
		GEvents.clear();
		World.Tick(16.0f);
		CHECK(GEvents.empty());
		CHECK(World.GetActorCount() == 1);

		// Destroy() inside ForEachActor: every actor is still visited, nothing is freed mid-loop.
		for (int i = 0; i < 3; i++) World.SpawnActor<ATestActor>()->SetName("many");
		World.FlushPending();
		int Visited = 0;
		World.ForEachActor([&](AActor* Actor) { Visited++; Actor->Destroy(); });
		CHECK(Visited == 4);
		World.FlushPending();
		CHECK(World.GetActorCount() == 0);
	}

	void TestComponentLifecycle()
	{
		UWorld World;
		AForgetsSuper* Forgetful = World.SpawnActor<AForgetsSuper>();
		World.Tick(16.0f);
		CHECK(Forgetful->Recorder->HasBegunPlay() && Forgetful->Recorder->bBegan);	// begun anyway (error logged)
		bool bRecorderEnded = false;
		Forgetful->Recorder->EndedFlag = &bRecorderEnded;
		Forgetful->Destroy();
		World.FlushPending();	// ended anyway (error logged), then freed
		CHECK(bRecorderEnded);
		CHECK(World.GetActorCount() == 0);

		// A component created in another component's OnRegister is registered and begins play once.
		struct AOnRegister : public AActor { USpawnsComponentOnRegister* Spawner = nullptr;
			AOnRegister() { Spawner = CreateComponent<USpawnsComponentOnRegister>("Spawner"); } };
		AOnRegister* WithLate = World.SpawnActor<AOnRegister>();
		World.FlushPending();
		URecordingComponent* Late = WithLate->FindComponent<URecordingComponent>();
		CHECK(Late != nullptr && Late->bBegan);
		CHECK(WithLate->Spawner->Registers == 1);
	}

	class ATimerKiller : public AActor
	{
	public:
		AActor* Target = nullptr;
		FTimerHandle Handle;
		void BeginPlay() override
		{
			AActor::BeginPlay();
			GetWorld()->GetTimerManager().SetTimer(Handle, [this]() { if (Target) Target->Destroy(); }, 16.0f, false, this);
		}
	};

	class ATimerVictim : public AActor
	{
	public:
		int* Fired = nullptr;
		FTimerHandle Handle, ComponentHandle;
		void BeginPlay() override
		{
			AActor::BeginPlay();
			GetWorld()->GetTimerManager().SetTimer(Handle, [this]() { (*Fired)++; }, 16.0f, false, this);
			// Owned by a component: cleared with the actor too.
			GetWorld()->GetTimerManager().SetTimer(ComponentHandle, [this]() { (*Fired) += 100; }, 48.0f, false, GetRootComponent());
		}
	};

	void TestTimerOwners()
	{
		UWorld World;
		int Fired = 0;
		ATimerKiller* Killer = World.SpawnActor<ATimerKiller>();
		ATimerVictim* Victim = World.SpawnActor<ATimerVictim>();
		Victim->Fired = &Fired;
		Killer->Target = Victim;
		World.FlushPending();	// both begin; the killer's timer was set first
		World.Tick(16.0f);	// killer fires first and destroys the victim; the victim's timer is skipped
		CHECK(Fired == 0);
		World.Tick(64.0f);	// the component-owned timer was cleared with the actor
		CHECK(Fired == 0);
	}

	void TestCrossActorAttachment()
	{
		UWorld World;
		AFollower* Hand = World.SpawnActor<AFollower>(FVector2D(100, 100));
		AFollower* Held = World.SpawnActor<AFollower>(FVector2D(0, 0));
		World.FlushPending();
		CHECK(Held->GetRootComponent()->AttachTo(Hand->Probe, FVector2D(0, -4)));
		CHECK(Held->GetActorLocation() == FVector2D(113, 96));

		// No cycles: the hand's root cannot attach below the held actor.
		CHECK(!Hand->GetRootComponent()->AttachTo(Held->Probe));

		// The parent's actor goes away: the child is detached and keeps its world location.
		Hand->Destroy();
		World.FlushPending();
		CHECK(Held->GetRootComponent()->GetAttachParent() == nullptr);
		CHECK(Held->GetActorLocation() == FVector2D(113, 96));
	}

	void TestTickFilter()
	{
		UWorld World;
		ATestActor* Near = World.SpawnActor<ATestActor>(FVector2D(100, 0));
		ATestActor* Far = World.SpawnActor<ATestActor>(FVector2D(900, 0));
		ATestActor* Always = World.SpawnActor<ATestActor>(FVector2D(900, 0));
		Always->bAlwaysTick = true;
		World.SetTickFilter([](const AActor* Actor) { return Actor->GetActorLocation().X < 500; });
		World.Tick(16.0f);
		World.Tick(16.0f);
		CHECK(Near->Ticks == 2 && Far->Ticks == 0 && Always->Ticks == 2);
	}

	void TestDestroyBeforeEntering()
	{
		GEvents.clear();
		UWorld World;
		ATestActor* Actor = World.SpawnActor<ATestActor>();
		Actor->SetName("never");
		Actor->Destroy();	// destroyed before entering: freed at the boundary, never begins play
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

	// A box placed by its left/top edge (the legacy platform: l = x - cw / 2, r = l + cw * length),
	// and the one-way rule.
	void TestEdgeBox()
	{
		const float Cells[] = { 16.0f, 12.5f, 7.3f };
		const int Lengths[] = { 1, 3, 7 };
		for (float cw : Cells)
		{
			for (int length : Lengths)
			{
				float x = 123.457f, y = 301.1f, ch = 16.0f;
				UBoxComponent Box;
				Box.bUseMinOffset = true;
				float cwDiv2 = cw / 2;
				Box.MinOffset = FVector2D(-cwDiv2, -(ch / 2));
				Box.BoxSize = FVector2D(cw * length, ch);
				Box.SetWorldLocation(FVector2D(x, y));
				FBox2D B = Box.GetCollisionBox();
				float l = x - cwDiv2, t = y - ch / 2, r = l + cw * length, b = t + ch;
				CHECK(B.Min.X == l && B.Min.Y == t && B.Max.X == r && B.Max.Y == b);
			}
		}
		UBoxComponent Live;
		bool bAlive = true;
		Live.BlockingQuery = [&bAlive]() { return bAlive; };
		CHECK(Live.IsBlockingCollider());
		bAlive = false;
		CHECK(!Live.IsBlockingCollider());
		UBoxComponent OneWay;
		OneWay.bOneWayTop = true;
		CHECK(OneWay.AcceptsHit(0, -1) && !OneWay.AcceptsHit(0, 1) && !OneWay.AcceptsHit(1, 0));
	}

	void TestBlockingOverlap()
	{
		UBoxComponent Ground;
		Ground.bBlocking = true;
		Ground.BoxSize = FVector2D(32, 16);
		Ground.SetWorldLocation(FVector2D(16, 8));		// 0..32 x 0..16
		UBoxComponent Coin;		// not blocking
		Coin.bBlocking = false;
		Coin.BoxSize = FVector2D(16, 16);
		Coin.SetWorldLocation(FVector2D(48, 8));
		std::vector<ICollider*> Targets = { &Ground, &Coin };
		auto Probe = [](float X, float Y) { return FBox2D(FVector2D(X - 1, Y), FVector2D(X + 1, Y + 4)); };
		CHECK(FCollisionSystem::AnyBlockingOverlap(Probe(10, 0), Targets));		// on the ground
		CHECK(!FCollisionSystem::AnyBlockingOverlap(Probe(40, 0), Targets));	// past its end (the coin does not count)
		CHECK(!FCollisionSystem::AnyBlockingOverlap(Probe(33, 0), Targets));	// touching the edge only
		CHECK(!FCollisionSystem::AnyBlockingOverlap(Probe(10, 0), Targets, &Ground));
		Ground.bCollisionEnabled = false;
		CHECK(!FCollisionSystem::AnyBlockingOverlap(Probe(10, 0), Targets));
	}

	// The interleaved step (BeginStep / TickActor / EnterPendingSpawns / EndStep): an actor entering
	// during the step ticks in it but is not a collision target until the next step.
	class ABoxActor : public AActor
	{
	public:
		ABoxActor() { Box = CreateComponent<UBoxComponent>("Box"); Box->AttachTo(GetRootComponent()); }
		void Tick(float) override { Ticks++; }
		UBoxComponent* Box;
		int Ticks = 0;
	};

	void TestInterleavedStep()
	{
		UWorld World;
		ABoxActor* A = World.SpawnActor<ABoxActor>();
		World.BeginStep(16.0f);
		ABoxActor* B = World.SpawnActor<ABoxActor>();
		std::vector<AActor*> Entered;
		World.EnterPendingSpawns(&Entered);
		CHECK(Entered.size() == 1 && Entered[0] == B && B->HasBegunPlay());
		CHECK(World.TickActor(A, 16.0f) && World.TickActor(B, 16.0f));
		CHECK(A->Ticks == 1 && B->Ticks == 1);
		std::vector<ICollider*> Colliders;
		World.GatherColliders(Colliders);
		CHECK(Colliders.size() == 1 && Colliders[0] == A->Box);	// B entered this step
		World.EndStep();
		World.BeginStep(16.0f);
		Colliders.clear();
		World.GatherColliders(Colliders);
		CHECK(Colliders.size() == 2);
		B->Destroy();
		CHECK(!World.TickActor(B, 16.0f));	// pending kill: skipped
		World.EndStep();
		CHECK(World.GetActorCount() == 1);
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

	// ---------------------------------------------------------------- input

	void TestInputKeys()
	{
		CHECK(FInputKeys::FromName("space") == FInputKeys::FromName("SPACE") && FInputKeys::FromName("SPACE") > 0);
		CHECK(FInputKeys::FromName("dik:57") == 57);
		CHECK(FInputKeys::FromName("dik:5x") == -1 && FInputKeys::FromName("dik:0") == -1);
		CHECK(FInputKeys::FromName("NOPE") == -1);
		CHECK(FInputKeys::FromName(FInputKeys::ToName(FInputKeys::FromName("F5"))) == FInputKeys::FromName("F5"));
		CHECK(FInputKeys::ToName(200 + 50) == "dik:250");
		CHECK(FInputKeys::FromName("gamepad_a") == EGamepadKey::A && FInputKeys::ToName(EGamepadKey::LeftStickRight) == "GAMEPAD_LSTICK_RIGHT");
		for (int Key = EGamepadKey::First; Key < EGamepadKey::End; Key++) CHECK(FInputKeys::FromName(FInputKeys::ToName(Key)) == Key);
	}

	// An action with several keys: pressed by the first key down, released by the last key up.
	void TestMultiKeyAction()
	{
		UWorld World;
		APlayerController* Controller = World.SpawnActor<APlayerController>();
		Controller->GetInputMap().AddMapping("Run", 10);
		Controller->GetInputMap().AddMapping("Run", 11);
		Controller->GetInputMap().AddMapping("Jump", 12);
		std::vector<std::string> Log;
		UInputComponent* Input = Controller->GetInputComponent();
		Input->BindAction("Run", EInputEvent::Pressed, [&]() { Log.push_back("+Run"); });
		Input->BindAction("Run", EInputEvent::Released, [&]() { Log.push_back("-Run"); });
		Input->BindAction("Jump", EInputEvent::Pressed, [&]() { Log.push_back("+Jump"); });
		Input->BindAction("Jump", EInputEvent::Released, [&]() { Log.push_back("-Jump"); });
		Controller->InputKey(10, EInputEvent::Pressed);
		Controller->InputKey(11, EInputEvent::Pressed);	// Run already down
		Controller->InputKey(12, EInputEvent::Pressed);
		Controller->InputKey(11, EInputEvent::Released);	// 10 still holds Run
		Controller->InputKey(12, EInputEvent::Released);
		Controller->InputKey(10, EInputEvent::Released);
		Controller->InputKey(10, EInputEvent::Released);	// a release without a press still dispatches (as before)
		CHECK((Log == std::vector<std::string>{ "+Run", "+Jump", "-Jump", "-Run", "-Run" }));
		// A handler that sends more key events (resuming from pause does): no stale state.
		Input->BindAction("Pause", EInputEvent::Pressed, [&]() { Controller->InputKey(10, EInputEvent::Released); });
		Controller->GetInputMap().AddMapping("Pause", 13);
		Log.clear();
		Controller->InputKey(10, EInputEvent::Pressed);
		Controller->InputKey(13, EInputEvent::Pressed);
		Controller->InputKey(13, EInputEvent::Released);
		Controller->InputKey(10, EInputEvent::Pressed);
		CHECK((Log == std::vector<std::string>{ "+Run", "-Run", "+Run" }));
	}

	void TestInputConfig()
	{
		const int Space = FInputKeys::FromName("SPACE"), S = FInputKeys::FromName("S"), A = FInputKeys::FromName("A");
		const int Z = FInputKeys::FromName("Z"), W = FInputKeys::FromName("W");
		FInputMap Map;
		Map.AddMapping("Jump", S);
		Map.AddMapping("Run", A);
		Map.AddMapping("Start", W);
		Map.AddMapping("Up", W);
		FInputConfig Config;
		Config.LoadText("; comment\n[Other]\nJump=Q\n[ActionMappings]\nJump = SPACE, S ; two keys\nRun=Z\nRun=Z, NOPE\nStart=\nFly=A\nbroken\nUp=NOPE\n");
		CHECK(Config.GetErrors().size() == 4);	// [Other], NOPE, broken, NOPE
		std::vector<std::string> Errors;
		Config.ApplyTo(Map, &Errors);
		CHECK(Errors.size() == 1);	// Fly is not an action
		CHECK((Map.GetKeysForAction("Jump") == std::vector<int>{ Space, S }));
		CHECK((Map.GetKeysForAction("Run") == std::vector<int>{ Z }));
		CHECK(Map.GetKeysForAction("Start").empty() && Map.HasAction("Start"));
		CHECK((Map.GetActions() == std::vector<std::string>{ "Jump", "Run", "Start", "Up" }));	// order kept
		CHECK((Map.GetActionsForKey(W) == std::vector<std::string>{ "Up" }));	// Up=NOPE kept W
		CHECK(Map.GetActionsForKey(A).empty());
		CHECK(Map.GetActionsForKey(FInputMap::NoKey).empty());
		CHECK(!Map.IsActionDown("Start", [](int) { return true; }));
	}
}

int RunEngineTests(FILE* Out)
{
	GOut = Out;
	GFailures = 0;
	GChecks = 0;

	TestBox();
	TestLegacyBox();
	TestEdgeBox();
	TestBlockingOverlap();
	TestDelegates();
	TestTimers();
	TestWorldLifecycle();
	TestDestroyBeforeEntering();
	TestTickFilter();
	TestDeferredDestroyCases();
	TestComponentLifecycle();
	TestTimerOwners();
	TestCrossActorAttachment();
	TestAttachment();
	TestWorldTimers();
	TestInterleavedStep();
	TestInputKeys();
	TestInputConfig();
	TestMultiKeyAction();

	fprintf(GOut, "%s: %d checks, %d failed\n", GFailures == 0 ? "PASS" : "FAIL", GChecks, GFailures);
	return GFailures == 0 ? 0 : 1;
}
