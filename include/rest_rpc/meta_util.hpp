#ifndef REST_RPC_META_UTIL_HPP
#define REST_RPC_META_UTIL_HPP


#include <functional>

namespace rest_rpc {

template <typename T>
struct function_traits;

template <typename Ret, typename Arg, typename... Args>
struct function_traits<Ret(Arg, Args...)> {
    using function_type = Ret(Arg, Args...);
    using return_type = Ret;
    using stl_function_type = std::function<function_type>;
    using pointer = Ret (*)(Arg, Args...);
    using tuple_type = std::tuple<Arg, Args...>;
    using bare_tuple_type = std::tuple<std::remove_const_t<std::remove_reference_t<Args>>...>;
    using args_tuple =
        std::tuple<std::string, Arg, std::remove_const_t<std::remove_reference_t<Args>>...>;
    using args_tuple_2nd =
        std::tuple<std::string, std::remove_const_t<std::remove_reference_t<Args>>...>;
};

template <typename Ret>
struct function_traits<Ret()> {
    using function_type = Ret();
    using return_type = Ret;
    using stl_function_type = std::function<function_type>;
    using pointer = Ret (*)();
    using tuple_type = std::tuple<>;
    using bare_tuple_type = std::tuple<>;
    using args_tuple = std::tuple<std::string>;
    using args_tuple_2nd = std::tuple<std::string>;
};

template <typename Ret, typename... Args>
struct function_traits<Ret (*)(Args...)> : function_traits<Ret(Args...)> {};

template <typename Ret, typename... Args>
struct function_traits<std::function<Ret(Args...)>> : function_traits<Ret(Args...)> {};

template <typename ReturnType, typename ClassType, typename... Args>
struct function_traits<ReturnType (ClassType::*)(Args...)> : function_traits<ReturnType(Args...)> {
};

template <typename ReturnType, typename ClassType, typename... Args>
struct function_traits<ReturnType (ClassType::*)(Args...) const>
    : function_traits<ReturnType(Args...)> {};

template <typename Callable>
struct function_traits : function_traits<decltype(&Callable::operator())> {};

} // namespace rest_rpc

#endif // REST_RPC_META_UTIL_HPP
