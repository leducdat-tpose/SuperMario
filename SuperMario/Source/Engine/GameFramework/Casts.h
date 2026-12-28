#pragma once

// Cast<T>(Object): the object as a T, or nullptr (Unreal style; checked at run time).
template <typename T, typename U>
T* Cast(U* Object) { return dynamic_cast<T*>(Object); }
template <typename T, typename U>
const T* Cast(const U* Object) { return dynamic_cast<const T*>(Object); }
