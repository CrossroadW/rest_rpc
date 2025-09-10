#ifndef REST_RPC_ROUTER_H_
#define REST_RPC_ROUTER_H_

#include "asio/detail/noncopyable.hpp"
#include "codec.h"
#include "md5.hpp"
#include "meta_util.hpp"
#include <functional>
#include <string>
#include <unordered_map>

namespace rest_rpc::rpc_service {
class connection;

enum class router_error {
    ok,
    no_such_function,
    has_exception,
    unkonw
};

struct route_result_t {
    router_error ec = router_error::unkonw;
    std::string result;
};


class router : asio::noncopyable {
public:
    template <bool is_pub = false, typename Function>
    void register_handler(std::string const &name, Function f, bool pub = false) {
        if (uint32_t key = MD5::MD5Hash32(name.data()); key2func_name_.contains(key)) {
            throw std::invalid_argument("duplicate registration key !");
        } else {
            key2func_name_.emplace(key, name);
            return register_nonmember_func<is_pub>(key, std::move(f));
        }
    }

    template <bool is_pub = false, typename Function, typename Self>
    void register_handler(std::string const &name, Function const &f, Self *self) {
        if (uint32_t key = MD5::MD5Hash32(name.data()); key2func_name_.contains(key)) {
            throw std::invalid_argument("duplicate registration key !");
        } else {
            key2func_name_.emplace(key, name);
            return register_member_func<is_pub>(key, f, self);
        }
    }

    void remove_handler(std::string const &name) {
        uint32_t key = MD5::MD5Hash32(name.data());
        this->map_invokers_.erase(key);
        key2func_name_.erase(key);
    }

    std::string get_name_by_key(uint32_t key) {
        if (auto it = key2func_name_.find(key); it != key2func_name_.end()) {
            return it->second;
        }
        return std::to_string(key);
    }

    template <typename T>
    route_result_t route(uint32_t key, std::string_view data, std::weak_ptr<T> conn) {
        route_result_t route_result{};
        std::string result;
        try {
            msgpack_codec codec;
            if (auto it = map_invokers_.find(key); it == map_invokers_.end()) {
                result = codec.pack_args_str(result_code::FAIL,
                                             "unknown function: " + get_name_by_key(key));
                route_result.ec = router_error::no_such_function;
            } else {
                it->second(conn, data, result);
                route_result.ec = router_error::ok;
            }
        } catch (std::exception const &ex) {
            msgpack_codec codec;
            result = codec.pack_args_str(
                result_code::FAIL, std::string("exception occur when call").append(ex.what()));
            route_result.ec = router_error::has_exception;
        } catch (...) {
            msgpack_codec codec;
            result = codec.pack_args_str(
                result_code::FAIL,
                std::string("unknown exception occur when call ").append(get_name_by_key(key)));
            route_result.ec = router_error::no_such_function;
        }

        route_result.result = std::move(result);

        return route_result;
    }

    router() = default;

private:
    router(router const &) = delete;
    router(router &&) = delete;

    template <typename F, typename... Args>
    static void call(F const &f, std::weak_ptr<connection> ptr, std::string &result,
                     std::tuple<Args...> tp) {
        if constexpr (std::is_void_v<std::invoke_result_t<F, std::weak_ptr<connection>, Args...>>) {
            std::apply([&]<typename... T0>(
                           T0 &&...args) { std::invoke(f, ptr, std::forward<T0>(args)...); },
                       std::move(tp));
            result = msgpack_codec::pack_args_str(result_code::OK);
        } else {
            auto result_val = std::apply(
                [&]<typename... T0>(T0 &&...args) {
                    return std::invoke(f, ptr, std::forward<T0>(args)...);
                },
                std::move(tp));
            result = msgpack_codec::pack_args_str(result_code::OK, result_val);
        }
    }

    template <typename F, typename Self, typename... Args>
    static void call_member(F const &f, Self *self, std::weak_ptr<connection> ptr,
                            std::string &result, std::tuple<Args...> tp) {
        if constexpr (std::is_void_v<
                          std::invoke_result_t<F, Self *, std::weak_ptr<connection>, Args...>>) {
            // void 返回值的情况
            std::apply(
                [&]<typename... T0>(T0 &&...args) {
                    std::invoke(f, self, ptr, std::forward<T0>(args)...);
                },
                std::move(tp));
            result = msgpack_codec::pack_args_str(result_code::OK);
        } else {
            // 非 void 返回值的情况
            auto invoke_result = std::apply(
                [&]<typename... T0>(T0 &&...args) {
                    return std::invoke(f, self, ptr, std::forward<T0>(args)...);
                },
                std::move(tp));
            result = msgpack_codec::pack_args_str(result_code::OK, invoke_result);
        }
    }

    template <bool is_pub, typename Function>
    void register_nonmember_func(uint32_t key, Function f) {
        this->map_invokers_[key] = [f](std::weak_ptr<connection> conn, std::string_view str,
                                       std::string &result) {
            using args_tuple = typename function_traits<Function>::bare_tuple_type;
            msgpack_codec codec;
            try {
                auto tp = codec.unpack<args_tuple>(str.data(), str.size());
                if constexpr (is_pub) {
                    auto &last_arg =
                        std::get<std::tuple_size_v<std::decay_t<decltype(tp)>> - 1>(tp);
                    last_arg =
                        msgpack_codec{}.unpack<std::string>(last_arg.data(), last_arg.size());
                }
                call(f, conn, result, std::move(tp));
            } catch (std::invalid_argument &e) {
                result = codec.pack_args_str(result_code::FAIL, e.what());
            } catch (std::exception const &e) {
                result = codec.pack_args_str(result_code::FAIL, e.what());
            }
        };
    }

    template <bool is_pub, typename Function, typename Self>
    void register_member_func(uint32_t key, Function const &f, Self *self) {
        this->map_invokers_[key] = [f, self](std::weak_ptr<connection> conn, std::string_view str,
                                             std::string &result) {
            using args_tuple = typename function_traits<Function>::bare_tuple_type;
            msgpack_codec codec;
            try {
                auto tp = codec.unpack<args_tuple>(str.data(), str.size());
                if constexpr (is_pub) {
                    auto &last_arg =
                        std::get<std::tuple_size_v<std::decay_t<decltype(tp)>> - 1>(tp);
                    last_arg =
                        msgpack_codec{}.unpack<std::string>(last_arg.data(), last_arg.size());
                }
                call_member(f, self, conn, result, std::move(tp));
            } catch (std::invalid_argument &e) {
                result = codec.pack_args_str(result_code::FAIL, e.what());
            } catch (std::exception const &e) {
                result = codec.pack_args_str(result_code::FAIL, e.what());
            }
        };
    }

    std::unordered_map<
        uint32_t, std::function<void(std::weak_ptr<connection>, std::string_view, std::string &)>>
        map_invokers_;
    std::unordered_map<uint32_t, std::string> key2func_name_;
};
} // namespace rest_rpc::rpc_service

#endif // REST_RPC_ROUTER_H_
