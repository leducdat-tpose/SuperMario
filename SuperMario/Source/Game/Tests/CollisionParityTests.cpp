#include "GameTests.h"

#include <cstdio>
#include <cstring>
#include <memory>
#include <random>
#include <string>
#include <vector>

#include "Collision.h"
#include "GameObject.h"
#include "LegacyCollision.h"

/*
	Parity test: FCollisionSystem (new engine) against CCollision (legacy) on the same scenes.

	Each case builds two identical sets of objects (a moving source and up to 6 targets with random
	boxes, speeds, blocking flags and one-way rules) and moves the source once with each solver. The
	source reacts to hits like the game objects do (it stops on the hit axis, so the second sweep sees
	the changed velocity). Positions must match bit for bit and the callbacks must arrive in the same
	order with the same data.
*/
namespace
{
	class CParityBox : public CGameObject
	{
	public:
		float Width = 16, Height = 16;
		int Blocking = 1;
		int OneWay = 0;			// 1: only blocks hits from above (like the legacy one-way platforms)
		bool bStopOnHit = true;
		std::string Id;
		std::vector<std::string>* Log = nullptr;

		CParityBox(float x, float y) : CGameObject(x, y) {}

		void GetBoundingBox(float& l, float& t, float& r, float& b) override
		{
			l = x - Width / 2; t = y - Height / 2; r = l + Width; b = t + Height;
		}
		void Render() override {}
		int IsCollidable() override { return 1; }
		int IsBlocking() override { return Blocking; }
		int IsDirectionColliable(float nx, float ny) override { return OneWay ? (ny == -1 ? 1 : 0) : 1; }

		void OnNoCollision(DWORD dt) override
		{
			x += vx * dt;
			y += vy * dt;
			if (Log) Log->push_back("none");
		}

		void OnCollisionWith(LPCOLLISIONEVENT e) override
		{
			CParityBox* Other = static_cast<CParityBox*>(e->obj);
			char Line[200];
			sprintf_s(Line, "hit %s t=%.9g n=%g,%g d=%.9g,%.9g at %.9g,%.9g", Other->Id.c_str(), e->t, e->nx, e->ny, e->dx, e->dy, x, y);
			if (Log) Log->push_back(Line);
			if (bStopOnHit && e->obj->IsBlocking())
			{
				if (e->ny != 0) vy = 0;
				if (e->nx != 0) vx = 0;
			}
		}

		void SetSpeedDirect(float Vx, float Vy) { vx = Vx; vy = Vy; }
	};

	struct FScene
	{
		std::vector<std::unique_ptr<CParityBox>> Objects;	// [0] is the source
		std::vector<std::string> Log;
	};

	void BuildScene(std::mt19937& Rng, FScene& Scene)
	{
		auto Uniform = [&](float Lo, float Hi) { return std::uniform_real_distribution<float>(Lo, Hi)(Rng); };
		auto Chance = [&](float P) { return std::uniform_real_distribution<float>(0, 1)(Rng) < P; };

		int Targets = 1 + (int)(Rng() % 6);
		for (int i = 0; i <= Targets; i++)
		{
			// Some targets on a grid (ties in time), others anywhere near the source.
			float X = i == 0 ? 100.0f : (Chance(0.5f) ? 100.0f + 16.0f * (float)((int)(Rng() % 3) - 1) : Uniform(78, 122));
			float Y = i == 0 ? 100.0f : (Chance(0.5f) ? 100.0f + 16.0f * (float)((int)(Rng() % 3) - 1) : Uniform(78, 122));
			// Keep targets out of the source's start box: sweeps only report hits that start apart.
			if (i != 0 && X > 84 && X < 116 && Y > 80 && Y < 120) Y += Chance(0.5f) ? 24.0f : -24.0f;
			std::unique_ptr<CParityBox> Box(new CParityBox(X, Y));
			Box->Id = i == 0 ? "src" : "t" + std::to_string(i);
			Box->Width = i == 0 ? (Chance(0.5f) ? 14.0f : 13.0f) : 16.0f * (float)(1 + Rng() % 3);
			Box->Height = i == 0 ? (Chance(0.5f) ? 24.0f : 12.0f) : 16.0f;
			Box->Blocking = Chance(0.75f) ? 1 : 0;
			Box->OneWay = (i != 0 && Chance(0.2f)) ? 1 : 0;
			float Speed = i == 0 ? 0.6f : 0.05f;
			Box->SetSpeedDirect(Chance(0.15f) ? 0.0f : Uniform(-Speed, Speed), Chance(0.15f) ? 0.0f : Uniform(-Speed, Speed) * (i == 0 ? 2.5f : 1.0f));
			Box->Log = &Scene.Log;
			Scene.Objects.push_back(std::move(Box));
		}
	}

	void CopyScene(const FScene& From, FScene& To)
	{
		for (const auto& Object : From.Objects)
		{
			std::unique_ptr<CParityBox> Copy(new CParityBox(Object->GetPositionX(), Object->GetPositionY()));
			float Vx, Vy;
			Object->GetSpeed(Vx, Vy);
			Copy->SetSpeedDirect(Vx, Vy);
			Copy->Width = Object->Width; Copy->Height = Object->Height;
			Copy->Blocking = Object->Blocking; Copy->OneWay = Object->OneWay; Copy->Id = Object->Id;
			Copy->Log = &To.Log;
			To.Objects.push_back(std::move(Copy));
		}
	}
}

int RunCollisionParityTests(FILE* Out, int Cases)
{
	std::mt19937 Rng(20261225);
	int Failures = 0;
	int Hits = 0;
	int CasesWithHit = 0, CasesWithTwoBlockingHits = 0;
	const DWORD Dt = 16;

	for (int Case = 0; Case < Cases; Case++)
	{
		FScene Legacy, Engine;
		BuildScene(Rng, Legacy);
		CopyScene(Legacy, Engine);

		// Legacy solver.
		std::vector<LPGAMEOBJECT> LegacyTargets;
		for (auto& Object : Legacy.Objects) LegacyTargets.push_back(Object.get());
		CCollision::GetInstance()->Process(Legacy.Objects[0].get(), Dt, &LegacyTargets);

		// New solver through the bridge.
		std::vector<std::unique_ptr<FLegacyCollider>> Colliders;
		std::vector<ICollider*> EngineTargets;
		for (auto& Object : Engine.Objects)
		{
			Colliders.emplace_back(new FLegacyCollider(Object.get()));
			EngineTargets.push_back(Colliders.back().get());
		}
		FLegacySource Source(Engine.Objects[0].get(), Colliders[0].get());
		FCollisionSystem::Process(Source, (float)Dt, EngineTargets);

		int CaseHits = 0, BlockingHits = 0;
		for (const std::string& Line : Legacy.Log)
		{
			if (Line.rfind("hit", 0) == 0) CaseHits++;
		}
		Hits += CaseHits;
		if (CaseHits > 0) CasesWithHit++;
		float Vx, Vy;
		Legacy.Objects[0]->GetSpeed(Vx, Vy);
		if (Vx == 0 && Vy == 0 && CaseHits >= 2) CasesWithTwoBlockingHits++;
		float Lx = Legacy.Objects[0]->GetPositionX(), Ly = Legacy.Objects[0]->GetPositionY();
		float Ex = Engine.Objects[0]->GetPositionX(), Ey = Engine.Objects[0]->GetPositionY();
		bool bSamePosition = memcmp(&Lx, &Ex, sizeof(float)) == 0 && memcmp(&Ly, &Ey, sizeof(float)) == 0;
		if (!bSamePosition || Legacy.Log != Engine.Log)
		{
			Failures++;
			if (Failures <= 5)
			{
				fprintf(Out, "FAIL collision parity case %d: legacy %.9g,%.9g engine %.9g,%.9g\n", Case, Lx, Ly, Ex, Ey);
				for (size_t i = 0; i < Legacy.Log.size() || i < Engine.Log.size(); i++)
				{
					fprintf(Out, "  legacy: %s\n", i < Legacy.Log.size() ? Legacy.Log[i].c_str() : "-");
					fprintf(Out, "  engine: %s\n", i < Engine.Log.size() ? Engine.Log[i].c_str() : "-");
				}
			}
		}
	}

	fprintf(Out, "%s: collision parity, %d cases (%d with hits, %d stopped on both axes), %d hits, %d mismatches\n",
		Failures == 0 ? "PASS" : "FAIL", Cases, CasesWithHit, CasesWithTwoBlockingHits, Hits, Failures);
	return Failures;
}
