#pragma once

#include <functional>
#include <utility>
#include <vector>

/*
	Delegates (Unreal style, simplified: no reflection, std::function underneath).

	TDelegate<void(int)>          single binding:  Bind(...), IsBound(), Execute(...), ExecuteIfBound(...)
	TMulticastDelegate<void(int)> many bindings:   Add(...) -> FDelegateHandle, Remove(handle),
	                                               RemoveAll(owner), Broadcast(...)

	Bindings made with an owner pointer can be removed together with RemoveAll(owner); objects
	remove their bindings in EndPlay, so a broadcast never calls into a destroyed object.
	Broadcast works on a copy of the binding list, so handlers may add or remove bindings.
*/

template <typename Signature>
class TDelegate;

template <typename Ret, typename... Args>
class TDelegate<Ret(Args...)>
{
public:
	using FFunction = std::function<Ret(Args...)>;

	void Bind(FFunction Function) { Bound = std::move(Function); }

	template <typename T>
	void BindMember(T* Object, Ret (T::*Method)(Args...))
	{
		Bound = [Object, Method](Args... Params) -> Ret { return (Object->*Method)(std::forward<Args>(Params)...); };
	}

	void Unbind() { Bound = nullptr; }
	bool IsBound() const { return static_cast<bool>(Bound); }

	Ret Execute(Args... Params) const { return Bound(std::forward<Args>(Params)...); }

	// Returns true when a function was bound and called (the return value, if any, is dropped).
	bool ExecuteIfBound(Args... Params) const
	{
		if (!Bound) return false;
		Bound(std::forward<Args>(Params)...);
		return true;
	}

private:
	FFunction Bound;
};

struct FDelegateHandle
{
	unsigned int Id = 0;
	bool IsValid() const { return Id != 0; }
	bool operator==(const FDelegateHandle& Other) const { return Id == Other.Id; }
};

template <typename Signature>
class TMulticastDelegate;

template <typename... Args>
class TMulticastDelegate<void(Args...)>
{
public:
	using FFunction = std::function<void(Args...)>;

	FDelegateHandle Add(FFunction Function, const void* Owner = nullptr)
	{
		FDelegateHandle Handle{ ++LastId };
		Bindings.push_back({ Handle, Owner, std::move(Function) });
		return Handle;
	}

	template <typename T>
	FDelegateHandle AddMember(T* Object, void (T::*Method)(Args...))
	{
		return Add([Object, Method](Args... Params) { (Object->*Method)(std::forward<Args>(Params)...); }, Object);
	}

	void Remove(FDelegateHandle Handle)
	{
		for (size_t i = 0; i < Bindings.size(); i++)
		{
			if (Bindings[i].Handle == Handle) { Bindings.erase(Bindings.begin() + i); return; }
		}
	}

	void RemoveAll(const void* Owner)
	{
		for (size_t i = 0; i < Bindings.size();)
		{
			if (Bindings[i].Owner == Owner) Bindings.erase(Bindings.begin() + i);
			else i++;
		}
	}

	void Clear() { Bindings.clear(); }
	bool IsBound() const { return !Bindings.empty(); }
	size_t Num() const { return Bindings.size(); }

	void Broadcast(Args... Params) const
	{
		// Copy: a handler may add or remove bindings while we iterate.
		std::vector<FBinding> Snapshot = Bindings;
		for (const FBinding& Binding : Snapshot) Binding.Function(Params...);
	}

private:
	struct FBinding
	{
		FDelegateHandle Handle;
		const void* Owner;
		FFunction Function;
	};

	std::vector<FBinding> Bindings;
	unsigned int LastId = 0;
};
