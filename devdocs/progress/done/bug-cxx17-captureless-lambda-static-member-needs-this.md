# bug: a captureless lambda calling a static member beside non-static overloads needed `this`

cmake cmGeneratorExpressionNode.cxx, in a captureless lambda:

    return cmList::append(list, args.begin(), args.end());

cmList::append has non-static overloads, including
`template <class It> iterator append (It, It, EmptyElements = ...)`, and
static ones, including `template <class It> static std::string &append
(std::string &, It, It)`. The call analysis built the implicit `this->` as
soon as one candidate was non-static, before overload resolution: "`this`
is not captured by this lambda". In a lambda that cannot reach `this` (no
this or *this capture, no default capture), it is no longer built, and
overload resolution picks the static one.

The unit now stops at :1530, an ambiguous `set` (frank's overload group,
as cmListCommand.cxx).

Test: cpp17/captureless_lambda_calls_static_member_beside_non_static.
