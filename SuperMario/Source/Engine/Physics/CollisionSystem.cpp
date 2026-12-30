#include "CollisionSystem.h"

#include <algorithm>

// Port of CCollision::SweptAABB. Kept operation for operation (including float types and the huge
// sentinel values) so results match the legacy code bit for bit.
void FCollisionSystem::SweptAABB(const FBox2D& Moving, const FVector2D& Delta, const FBox2D& Static,
	float& t, float& nx, float& ny)
{
	const float ml = Moving.Min.X, mt = Moving.Min.Y, mr = Moving.Max.X, mb = Moving.Max.Y;
	const float sl = Static.Min.X, st = Static.Min.Y, sr = Static.Max.X, sb = Static.Max.Y;
	const float dx = Delta.X, dy = Delta.Y;

	float dx_entry = 0, dx_exit = 0, tx_entry, tx_exit;
	float dy_entry = 0, dy_exit = 0, ty_entry, ty_exit;
	float t_entry;
	float t_exit;

	t = -1.0f;			// no collision
	nx = ny = 0;

	// Broad-phase test
	float bl = dx > 0 ? ml : ml + dx;
	float bt = dy > 0 ? mt : mt + dy;
	float br = dx > 0 ? mr + dx : mr;
	float bb = dy > 0 ? mb + dy : mb;

	if (br < sl || bl > sr || bb < st || bt > sb) return;

	if (dx == 0 && dy == 0) return;		// not moving: no collision

	if (dx > 0)
	{
		dx_entry = sl - mr;
		dx_exit = sr - ml;
	}
	else if (dx < 0)
	{
		dx_entry = sr - ml;
		dx_exit = sl - mr;
	}

	if (dy > 0)
	{
		dy_entry = st - mb;
		dy_exit = sb - mt;
	}
	else if (dy < 0)
	{
		dy_entry = sb - mt;
		dy_exit = st - mb;
	}

	if (dx == 0)
	{
		tx_entry = -9999999.0f;
		tx_exit = 99999999.0f;
	}
	else
	{
		tx_entry = dx_entry / dx;
		tx_exit = dx_exit / dx;
	}

	if (dy == 0)
	{
		ty_entry = -99999999999.0f;
		ty_exit = 99999999999.0f;
	}
	else
	{
		ty_entry = dy_entry / dy;
		ty_exit = dy_exit / dy;
	}

	if ((tx_entry < 0.0f && ty_entry < 0.0f) || tx_entry > 1.0f || ty_entry > 1.0f) return;

	// Written like the Windows max/min macros the legacy code used: for equal values they return the
	// second argument, which matters for the sign of zero (std::max/min return the first).
	t_entry = tx_entry > ty_entry ? tx_entry : ty_entry;
	t_exit = tx_exit < ty_exit ? tx_exit : ty_exit;

	if (t_entry > t_exit) return;

	t = t_entry;

	if (tx_entry > ty_entry)
	{
		ny = 0.0f;
		nx = dx > 0 ? -1.0f : 1.0f;
	}
	else
	{
		nx = 0.0f;
		ny = dy > 0 ? -1.0f : 1.0f;
	}
}

// Port of CCollision::SweptAABB(objSrc, dt, objDest) + CCollisionEvent::WasCollided.
bool FCollisionSystem::AnyBlockingOverlap(const FBox2D& Probe, const std::vector<ICollider*>& Targets, const ICollider* Ignore)
{
	for (ICollider* Target : Targets)
	{
		if (Target == nullptr || Target == Ignore || !Target->IsColliderActive()) continue;
		if (!Target->IsBlockingCollider() || !Target->AcceptsHit(0.0f, -1.0f)) continue;
		if (Target->GetCollisionBox().Intersects(Probe)) return true;
	}
	return false;
}

FCollisionSystem::FEvent FCollisionSystem::Sweep(const ICollisionSource& Source, float DeltaMs, ICollider* Target)
{
	FVector2D SourceVelocity = Source.GetCollisionVelocity();
	FVector2D TargetVelocity = Target->GetCollisionVelocity();
	float mdx = SourceVelocity.X * DeltaMs, mdy = SourceVelocity.Y * DeltaMs;
	float sdx = TargetVelocity.X * DeltaMs, sdy = TargetVelocity.Y * DeltaMs;
	FVector2D Delta(mdx - sdx, mdy - sdy);	// relative movement

	FEvent Event;
	SweptAABB(Source.GetCollisionBox(), Delta, Target->GetCollisionBox(), Event.Hit.Time, Event.Hit.NormalX, Event.Hit.NormalY);
	Event.Hit.Other = Target;
	Event.Hit.Delta = Delta;
	Event.Hit.bBlocking = Target->IsBlockingCollider();
	return Event;
}

// Port of CCollision::Filter with filterBlock = 1 (only blocking events).
void FCollisionSystem::Filter(std::vector<FEvent>& Events, int& OutX, int& OutY, bool bFilterX, bool bFilterY)
{
	float min_tx = 1.0f, min_ty = 1.0f;
	int min_ix = -1, min_iy = -1;
	for (int i = 0; i < (int)Events.size(); i++)
	{
		const FEvent& c = Events[i];
		if (c.bDeleted) continue;
		if (c.Hit.Other->IsColliderDeleted()) continue;
		if (!c.Hit.Other->IsBlockingCollider()) continue;

		if (c.Hit.Time < min_tx && c.Hit.NormalX != 0 && bFilterX) { min_tx = c.Hit.Time; min_ix = i; }
		if (c.Hit.Time < min_ty && c.Hit.NormalY != 0 && bFilterY) { min_ty = c.Hit.Time; min_iy = i; }
	}
	if (min_ix >= 0) OutX = min_ix;
	if (min_iy >= 0) OutY = min_iy;
}

// Port of CCollision::Process (Scan, Filter, resolve, callbacks).
void FCollisionSystem::Process(ICollisionSource& Source, float DeltaMs, const std::vector<ICollider*>& Targets)
{
	// Same gating as the legacy Process.
	if (!Source.IsSourceActive()) return;

	// Scan
	std::vector<FEvent> Events;
	const ICollider* Self = Source.GetSelfCollider();
	for (size_t i = 0; Source.CanScan() && i < Targets.size(); i++)
	{
		ICollider* Target = Targets[i];
		if (Target == nullptr || Target == Self || !Target->IsColliderActive()) continue;
		FEvent Event = Sweep(Source, DeltaMs, Target);
		const FHitResult& Hit = Event.Hit;
		if (Hit.Time >= 0.0f && Hit.Time <= 1.0f && Target->AcceptsHit(Hit.NormalX, Hit.NormalY))
			Events.push_back(Event);
	}
	// std::sort (not stable) like the legacy code, so ties end up in the same order.
	std::sort(Events.begin(), Events.end(), [](const FEvent& A, const FEvent& B) { return A.Hit.Time < B.Hit.Time; });

	if (Events.empty())
	{
		Source.OnNoCollision(DeltaMs);
		return;
	}

	int ColX = -1, ColY = -1;
	Filter(Events, ColX, ColY, true, true);

	FVector2D Position = Source.GetCollisionPosition();
	FVector2D Velocity = Source.GetCollisionVelocity();
	float x = Position.X, y = Position.Y;
	float dx = Velocity.X * DeltaMs, dy = Velocity.Y * DeltaMs;

	// Events appended by a re-sweep; indices stay valid because we only append.
	auto Resweep = [&](int Index) -> int
	{
		ICollider* Target = Events[Index].Hit.Other;
		Events[Index].bDeleted = true;
		FEvent Again = Sweep(Source, DeltaMs, Target);
		Events.push_back(Again);
		return (int)Events.size() - 1;
	};

	if (ColX >= 0 && ColY >= 0)
	{
		if (Events[ColY].Hit.Time < Events[ColX].Hit.Time)	// Y first
		{
			y += Events[ColY].Hit.Time * dy + Events[ColY].Hit.NormalY * BlockPushFactor;
			Source.SetCollisionPosition(FVector2D(x, y));
			FHitResult HitY = Events[ColY].Hit;
			Source.OnCollisionHit(HitY);

			// After correcting Y, is there still a collision on X? Re-sweep with the corrected position
			// (and the velocity as the callback left it).
			Resweep(ColX);
			int ColXOther = -1, Unused = ColY;
			Filter(Events, ColXOther, Unused, true, false);
			if (ColXOther >= 0)
			{
				x += Events[ColXOther].Hit.Time * dx + Events[ColXOther].Hit.NormalX * BlockPushFactor;
				FHitResult HitX = Events[ColXOther].Hit;
				Source.OnCollisionHit(HitX);
			}
			else
			{
				x += dx;
			}
		}
		else	// X first
		{
			x += Events[ColX].Hit.Time * dx + Events[ColX].Hit.NormalX * BlockPushFactor;
			Source.SetCollisionPosition(FVector2D(x, y));
			FHitResult HitX = Events[ColX].Hit;
			Source.OnCollisionHit(HitX);

			Resweep(ColY);
			int Unused = ColX, ColYOther = -1;
			Filter(Events, Unused, ColYOther, false, true);
			if (ColYOther >= 0)
			{
				y += Events[ColYOther].Hit.Time * dy + Events[ColYOther].Hit.NormalY * BlockPushFactor;
				FHitResult HitY = Events[ColYOther].Hit;
				Source.OnCollisionHit(HitY);
			}
			else
			{
				y += dy;
			}
		}
	}
	else if (ColX >= 0)
	{
		x += Events[ColX].Hit.Time * dx + Events[ColX].Hit.NormalX * BlockPushFactor;
		y += dy;
		FHitResult HitX = Events[ColX].Hit;
		Source.OnCollisionHit(HitX);
	}
	else if (ColY >= 0)
	{
		x += dx;
		y += Events[ColY].Hit.Time * dy + Events[ColY].Hit.NormalY * BlockPushFactor;
		FHitResult HitY = Events[ColY].Hit;
		Source.OnCollisionHit(HitY);
	}
	else
	{
		x += dx;
		y += dy;
	}
	Source.SetCollisionPosition(FVector2D(x, y));

	// Non-blocking hits (coins, triggers), in time order, as the legacy code reports them.
	for (size_t i = 0; i < Events.size(); i++)
	{
		const FEvent& Event = Events[i];
		if (Event.bDeleted) continue;
		if (Event.Hit.Other->IsBlockingCollider()) continue;	// blocking hits were handled above
		Source.OnCollisionHit(Event.Hit);
	}
}
