// a qualified member type asked while its class is still being
// instantiated is not remembered as unresolved. nlohmann/json's
// basic_json<> makes its iterator aliases, and through
// json_reverse_iterator<iterator> the iterator's
// internal_iterator<basic_json<>>, before basic_json<>'s own array_t
// exists: `typename BasicJsonType::array_t::iterator array_iterator`
// stayed unresolved in CxsResolveT's memo, so the iterator's operator*
// (assert (m_it.array_iterator != ...->end ())) found no viable
// operator!=, and a range-for over a json did not compile (also dump ()
// of an object). Reduced from nlohmann/json 3.12 single_include.
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <map>
#include <string>
#include <vector>
namespace nlohmann {
namespace detail
{
enum class value_t : std::uint8_t
{
    null,
    array
};
}
}
namespace nlohmann {
namespace detail
{
    template<typename T>
    using uncvref_t = typename std::remove_cv<typename std::remove_reference<T>::type>::type;
template<bool B, typename T = void>
using enable_if_t = typename std::enable_if<B, T>::type;
template<unsigned N> struct priority_tag : priority_tag < N - 1 > {};
template<> struct priority_tag<0> {};
template<typename T>
struct static_const
{
    static constexpr T value{};
};
}
}
namespace nlohmann {
namespace detail
{
template<typename ...Ts> struct make_void
{
    using type = void;
};
template<typename ...Ts> using void_t = typename make_void<Ts...>::type;
}
}
namespace nlohmann {
namespace detail
{
struct nonesuch
{
};
template<class Default,
         class AlwaysVoid,
         template<class...> class Op,
         class... Args>
struct detector
{
};
template<class Default, template<class...> class Op, class... Args>
struct detector<Default, void_t<Op<Args...>>, Op, Args...>
{
    using type = Op<Args...>;
};
template<template<class...> class Op, class... Args>
using detected_t = typename detector<nonesuch, void, Op, Args...>::type;
template<class Expected, template<class...> class Op, class... Args>
using is_detected_exact = std::is_same<Expected, detected_t<Op, Args...>>;
}
}
    namespace nlohmann {
    template<typename T = void, typename SFINAE = void>
    struct adl_serializer;
    template<template<typename U, typename V, typename... Args> class ObjectType =
    std::map,
    template<typename U, typename... Args> class ArrayType = std::vector,
    class StringType = std::string, class BooleanType = bool,
    class NumberIntegerType = std::int64_t,
    class NumberUnsignedType = std::uint64_t,
    class NumberFloatType = double,
    template<typename U> class AllocatorType = std::allocator,
    template<typename T, typename SFINAE = void> class JSONSerializer =
    adl_serializer,
    class BinaryType = std::vector<std::uint8_t>,
    class CustomBaseClass = void>
    class basic_json;
    using json = basic_json<>;
    }
namespace nlohmann {
namespace detail
{
template<typename> struct is_basic_json : std::false_type {};
template<typename T, typename... Args>
using to_json_function = decltype(T::to_json(std::declval<Args>()...));
template<typename T, typename... Args>
using from_json_function = decltype(T::from_json(std::declval<Args>()...));
template<typename BasicJsonType, typename T, typename = void>
struct has_from_json : std::false_type {};
template<typename BasicJsonType, typename T>
struct has_from_json < BasicJsonType, T, enable_if_t < !is_basic_json<T>::value >>
{
    using serializer = typename BasicJsonType::template json_serializer<T, void>;
    static constexpr bool value =
        is_detected_exact<void, from_json_function, serializer,
        const BasicJsonType&, T&>::value;
};
template<typename BasicJsonType, typename T, typename = void>
struct has_to_json : std::false_type {};
template<typename BasicJsonType, typename T>
struct has_to_json < BasicJsonType, T, enable_if_t < !is_basic_json<T>::value >>
{
    using serializer = typename BasicJsonType::template json_serializer<T, void>;
    static constexpr bool value =
        is_detected_exact<void, to_json_function, serializer, BasicJsonType&,
        T>::value;
};
template<typename T, typename = void>
struct json_type_of
{
    using type = T;
};
template<typename T>
using json_type_of_t = typename json_type_of<T>::type;
template <typename T>
struct is_default_constructible : std::is_default_constructible<T> {};
template<typename T, typename = void>
struct is_complete_type : std::false_type {};
template<typename T>
struct is_complete_type<T, decltype(void(sizeof(T)))> : std::true_type {};
template<typename RealIntegerType, typename CompatibleNumberIntegerType,
         typename = void>
struct is_compatible_integer_type_impl : std::false_type {};
template<typename RealIntegerType, typename CompatibleNumberIntegerType>
struct is_compatible_integer_type_impl <
    RealIntegerType, CompatibleNumberIntegerType,
    enable_if_t < std::is_integral<RealIntegerType>::value&&
    std::is_integral<CompatibleNumberIntegerType>::value&&
    !std::is_same<bool, CompatibleNumberIntegerType>::value >>
{
    static constexpr auto value = true;
};
template<typename RealIntegerType, typename CompatibleNumberIntegerType>
struct is_compatible_integer_type
    : is_compatible_integer_type_impl<RealIntegerType,
      CompatibleNumberIntegerType> {};
template<typename BasicJsonType, typename CompatibleNumberIntegerType, typename = void>
struct is_compatible_number_integer_type
    : is_compatible_integer_type<typename BasicJsonType::number_integer_t, CompatibleNumberIntegerType> {};
template<typename BasicJsonType, typename CompatibleType, typename = void>
struct is_compatible_type_impl: std::false_type {};
template<typename BasicJsonType, typename CompatibleType>
struct is_compatible_type_impl <
    BasicJsonType, CompatibleType,
    enable_if_t<is_complete_type<CompatibleType>::value >>
{
    static constexpr bool value =
        has_to_json<BasicJsonType, CompatibleType>::value;
};
template<typename BasicJsonType, typename CompatibleType>
struct is_compatible_type
    : is_compatible_type_impl<BasicJsonType, CompatibleType> {};
}
}
namespace nlohmann {
namespace detail
{
template < typename BasicJsonType, typename ArithmeticType,
           enable_if_t <
               std::is_arithmetic<ArithmeticType>::value&&
               !std::is_same<ArithmeticType, typename json_type_of_t<BasicJsonType>::boolean_t>::value,
               int > = 0 >
inline void from_json(const BasicJsonType& j, ArithmeticType& val)
{
    val = static_cast<ArithmeticType> (j.m_data.n);
}
struct from_json_fn
{
    template<typename BasicJsonType, typename T,
             int = 0>
    auto operator()(const BasicJsonType& j, T && val) const
    -> decltype(from_json(j, std::forward<T>(val)))
    {
        return from_json(j, std::forward<T>(val));
    }
};
}
namespace
{
 constexpr const auto& from_json =
    detail::static_const<detail::from_json_fn>::value;
}
}
namespace nlohmann {
namespace detail
{
template<typename BasicJsonType, typename CompatibleNumberIntegerType,
         enable_if_t<is_compatible_number_integer_type<BasicJsonType, CompatibleNumberIntegerType>::value, int> = 0>
inline void to_json(BasicJsonType& j, CompatibleNumberIntegerType val) noexcept
{
    j.m_data.n = val;
}
struct to_json_fn
{
    template<typename BasicJsonType, typename T>
    auto operator()(BasicJsonType& j, T&& val) const
    -> decltype(to_json(j, std::forward<T>(val)), void())
    {
        to_json(j, std::forward<T>(val));
    }
};
}
namespace
{
 constexpr const auto& to_json =
    detail::static_const<detail::to_json_fn>::value;
}
}
namespace nlohmann {
template<typename ValueType, typename>
struct adl_serializer
{
    template<typename BasicJsonType, typename TargetType = ValueType>
    static auto from_json(BasicJsonType && j, TargetType& val)
    -> decltype(::nlohmann::from_json(std::forward<BasicJsonType>(j), val), void())
    {
        ::nlohmann::from_json(std::forward<BasicJsonType>(j), val);
    }
    template<typename BasicJsonType, typename TargetType = ValueType>
    static auto to_json(BasicJsonType& j, TargetType && val)
    -> decltype(::nlohmann::to_json(j, std::forward<TargetType>(val)), void())
    {
        ::nlohmann::to_json(j, std::forward<TargetType>(val));
    }
};
}
namespace nlohmann {
namespace detail
{
template<typename BasicJsonType> struct internal_iterator
{
    typename BasicJsonType::array_t::iterator array_iterator {};
};
}
}
namespace nlohmann {
namespace detail
{
template<typename BasicJsonType>
class iter_impl
{
    using other_iter_impl = iter_impl<typename std::conditional<std::is_const<BasicJsonType>::value, typename std::remove_const<BasicJsonType>::type, const BasicJsonType>::type>;
    using pointer = typename std::conditional<std::is_const<BasicJsonType>::value,
          typename BasicJsonType::const_pointer,
          typename BasicJsonType::pointer>::type;
    using reference =
        typename std::conditional<std::is_const<BasicJsonType>::value,
        typename BasicJsonType::const_reference,
        typename BasicJsonType::reference>::type;
  public:
    reference operator*() const
    {
        if (__builtin_expect (!!(m_object->m_data.m_type == value_t::array), 1 ))
        {
            assert(m_it.array_iterator != m_object->m_data.m_value.array->end());
        }
        return *m_object;
    }
    iter_impl& operator++()
    {
        ++m_n;
        return *this;
    }
    template < typename IterImpl, detail::enable_if_t < (std::is_same<IterImpl, iter_impl>::value || std::is_same<IterImpl, other_iter_impl>::value), std::nullptr_t > = nullptr >
    bool operator!=(const IterImpl& other) const
    {
        return m_n != other.m_n;
    }
  public:
    pointer m_object = nullptr;
    int m_n = 0;
    internal_iterator<typename std::remove_const<BasicJsonType>::type> m_it {};
};
}
}
namespace nlohmann {
namespace detail
{
template<typename Base>
class json_reverse_iterator : public std::reverse_iterator<Base>
{
    auto key() const -> decltype(std::declval<Base>().key())
    {
    }
};
}
template<template<typename, typename, typename...> class ObjectType, template<typename, typename...> class ArrayType, class StringType, class BooleanType, class NumberIntegerType, class NumberUnsignedType, class NumberFloatType, template<typename> class AllocatorType, template<typename, typename = void> class JSONSerializer, class BinaryType, class CustomBaseClass>
class basic_json
{
    using basic_json_t = basic_json<ObjectType, ArrayType, StringType, BooleanType, NumberIntegerType, NumberUnsignedType, NumberFloatType, AllocatorType, JSONSerializer, BinaryType, CustomBaseClass>;
  private:
    template<typename BasicJsonType>
    using iter_impl = ::nlohmann::detail::iter_impl<BasicJsonType>;
    template<typename Base> using json_reverse_iterator = ::nlohmann::detail::json_reverse_iterator<Base>;
  public:
    using value_t = detail::value_t;
    template<typename T, typename SFINAE>
    using json_serializer = JSONSerializer<T, SFINAE>;
    using value_type = basic_json;
    using reference = value_type&;
    using const_reference = const value_type&;
    using allocator_type = AllocatorType<basic_json>;
    using pointer = typename std::allocator_traits<allocator_type>::pointer;
    using const_pointer = typename std::allocator_traits<allocator_type>::const_pointer;
    using iterator = iter_impl<basic_json>;
    using const_iterator = iter_impl<const basic_json>;
    using reverse_iterator = json_reverse_iterator<typename basic_json::iterator>;
    using default_object_comparator_t = std::less<StringType>;
    using object_t = ObjectType<StringType,
          basic_json,
          default_object_comparator_t,
          AllocatorType<std::pair<const StringType,
          basic_json>>>;
    using array_t = ArrayType<basic_json, AllocatorType<basic_json>>;
    using boolean_t = BooleanType;
    using number_integer_t = NumberIntegerType;
    union json_value
    {
        array_t* array;
    };
    basic_json(std::nullptr_t = nullptr) noexcept
    {
    }
    template < typename CompatibleType,
               typename U = detail::uncvref_t<CompatibleType>,
               detail::enable_if_t <
                   !detail::is_basic_json<U>::value && detail::is_compatible_type<basic_json_t, U>::value
                   , int > = 0 >
    basic_json(CompatibleType && val)
    {
        JSONSerializer<U>::to_json(*this, std::forward<CompatibleType>(val));
    }
  private:
    template < typename ValueType,
               detail::enable_if_t <
                   detail::is_default_constructible<ValueType>::value&&
                   detail::has_from_json<basic_json_t, ValueType>::value,
                   int > = 0 >
    ValueType get_impl(detail::priority_tag<0> ) const
    {
        ValueType ret{};
        JSONSerializer<ValueType>::from_json(*this, ret);
        return ret;
    }
  public:
    template < typename ValueTypeCV, typename ValueType = detail::uncvref_t<ValueTypeCV>>
    auto get() const
    -> decltype(std::declval<const basic_json_t&>().template get_impl<ValueType>(detail::priority_tag<4> {}))
    {
        return get_impl<ValueType> (detail::priority_tag<4> {});
    }
    reference operator[](typename object_t::key_type key)
    {
        return *this;
    }
    const_iterator begin() const noexcept
    {
        const_iterator i;
        i.m_object = this;
        return i;
    }
    iterator end() noexcept
    {
        iterator i;
        i.m_n = 2;
        return i;
    }
  public:
    struct data
    {
        value_t m_type = value_t::null;
        json_value m_value = {};
        long n = 0;
    };
    data m_data = {};
};
}
using json = nlohmann::json;
int main ()
{
    json j;
    j["a"] = 7;
    int s = 0;
    for (auto &e : j) s += e.get<int> ();
    std::printf ("%d\n", s);
}
