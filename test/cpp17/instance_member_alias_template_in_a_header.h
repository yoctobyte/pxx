#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>
template <typename Result> class Parser;
namespace AP {
class ParseResult { public: int errors = 0; };
template <typename Result>
typename std::enable_if<std::is_base_of<ParseResult, Result>::value, ParseResult *>::type
AsParseResultPtr (Result &result) { return &result; }
class Instance;
using KeywordAction = std::function<void (Instance &)>;
using KeywordNameAction = std::function<void (Instance &, std::string_view)>;
class ActionMap {
 public:
  std::vector<std::pair<std::string_view, KeywordAction>> Keywords;
  KeywordNameAction KeywordMissingValue;
};
class Base {
 public:
  using Instance = AP::Instance;
  using ParseResult = AP::ParseResult;
  ActionMap Bindings;
  bool MaybeBind (std::string_view name, KeywordAction action) {
    Bindings.Keywords.emplace_back (name, std::move (action));
    return true;
  }
  void BindKeywordMissingValue (KeywordNameAction action) {
    this->Bindings.KeywordMissingValue = std::move (action);
  }
};
class Instance {
 public:
  int count = 0;
  template <typename T> void Bind (std::optional<T> &optVal) { optVal = T (); ++count; }
  template <typename Result> friend class ::Parser;
};
}
template <typename Result> class Parser : private AP::Base {
 public:
  template <typename Range>
  bool Parse (Result &result, Range const &args) const {
    ParseResult *p = AP::AsParseResultPtr (result);
    return p != nullptr && args.size () > 0;
  }
};
template <> class Parser<void> : private AP::Base {
 public:
  int Run (std::string_view key) {
    Instance i;
    for (auto &k : Bindings.Keywords)
      if (k.first == key) k.second (i);
    if (i.count == 0 && Bindings.KeywordMissingValue) Bindings.KeywordMissingValue (i, key);
    return i.count;
  }
 protected:
  using Base::BindKeywordMissingValue;
  template <typename T>
  bool Bind (std::string_view name, T &ref) {
    return this->MaybeBind (name, [&ref] (Instance &instance) { instance.Bind (ref); });
  }
};
