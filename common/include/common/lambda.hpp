#pragma once

#define CTOR_LAMBDA(type)                                                                                    \
	[](auto&&... args) {                                                                                     \
		return type(std::forward<decltype(args)>(args)...);                                                  \
	}

#define FN_LAMBDA(func)                                                                                      \
	[](auto&&... args) {                                                                                     \
		return func(std::forward<decltype(args)>(args)...);                                                  \
	}

#define EXEC_LAMBDA                                                                                          \
	[](auto&& f) {                                                                                           \
		return std::invoke(f);                                                                               \
	}

#define EXPR_LAMBDA(var, expr)                                                                               \
	[](auto&& var) {                                                                                         \
		return expr;                                                                                         \
	}

#define CAP_EXPR_LAMBDA(cap, var, expr)                                                                      \
	[cap](auto&& var) {                                                                                      \
		return expr;                                                                                         \
	}

#define MEM_FN_LAMBDA(func)                                                                                  \
	[](auto&& obj) {                                                                                         \
		return obj.func();                                                                                   \
	}

#define MEM_FN_PROJ_LAMBDA(proj, func)                                                                       \
	[](auto&& obj) {                                                                                         \
		return std::invoke(proj, func);                                                                      \
	}

#define ENUMERATE_LAMBDA(var, expr)                                                                          \
	[](auto&& obj) {                                                                                         \
		const auto& [_, var] = obj;                                                                          \
		return expr;                                                                                         \
	}

#define CAP_ENUMERATE_LAMBDA(cap, var, expr)                                                                 \
	[cap](auto&& obj) {                                                                                      \
		const auto& [_, var] = obj;                                                                          \
		return expr;                                                                                         \
	}
