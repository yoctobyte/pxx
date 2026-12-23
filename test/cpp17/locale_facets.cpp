// a static data member of an extern template instance (std::collate<C>::id) is
// the library's: each facet by use_facet, and std::regex on char and wchar_t
#include <iomanip>
#include <iostream>
#include <locale>
#include <regex>
#include <sstream>
#include <string>
template <class F> void has (const std::locale &l) { std::cout << std::has_facet<F> (l) << (&std::use_facet<F> (l) != nullptr); }
template <class C> void all (const std::locale &l)
{
  has<std::ctype<C>> (l); has<std::collate<C>> (l); has<std::numpunct<C>> (l); has<std::num_get<C>> (l); has<std::num_put<C>> (l);
  has<std::moneypunct<C>> (l); has<std::moneypunct<C, true>> (l); has<std::money_get<C>> (l); has<std::money_put<C>> (l);
  has<std::time_get<C>> (l); has<std::time_put<C>> (l); has<std::messages<C>> (l); has<std::codecvt<C, char, std::mbstate_t>> (l);
  std::cout << '\n';
}
template <class C> void coll (const std::locale &l, const std::basic_string<C> &a, const std::basic_string<C> &b)
{
  auto &c = std::use_facet<std::collate<C>> (l);
  std::cout << c.compare (a.data (), a.data () + a.size (), b.data (), b.data () + b.size ()) << c.transform (a.data (), a.data () + 1).size ()
            << (c.hash (a.data (), a.data () + 2) == c.hash (b.data (), b.data () + 2)) << l (a, b) << '\n';
}
int main ()
{
  std::locale l;
  all<char> (l); all<wchar_t> (l);
  coll<char> (l, "abc", "abd"); coll<wchar_t> (l, L"abc", L"abd");
  std::cout << std::use_facet<std::numpunct<char>> (l).decimal_point () << std::use_facet<std::numpunct<char>> (l).truename () << '\n';
  std::tm t = {}; t.tm_year = 126; t.tm_mon = 11; t.tm_mday = 23; std::cout << std::put_time (&t, "%Y-%m-%d") << ' ';
  std::istringstream is ("2025-01-02"); std::tm u = {}; is >> std::get_time (&u, "%Y-%m-%d"); std::cout << u.tm_year << u.tm_mon << u.tm_mday << '\n';
  const char *pats[] = { "a+b", "^[a-c]*x$", "[[:digit:]]+", "(\\w+)@(\\w+)\\.com", "[^a-z]", "a{2,3}", "(ab|cd)*e", "\\bfoo\\b", "(a)(b)?\\1", "[[:alpha:]_][[:alnum:]_]*" };
  const char *strs[] = { "caab", "abcx", "x12y", "me@site.com", "aaa", "ababe", "a foo b", "aba", "_id9" };
  for (auto p : pats)
    {
      std::regex r (p), ri (p, std::regex::icase), rc (p, std::regex::collate);
      for (auto s : strs)
        {
          std::cmatch m; bool f = std::regex_search (s, m, r);
          std::cout << f << std::regex_match (s, r) << std::regex_search (s, ri) << std::regex_search (s, rc);
          if (f) for (auto &g : m) std::cout << '<' << g.str () << '>';
          std::cout << ' ';
        }
      std::cout << '\n';
    }
  std::string s = "one two  three"; std::regex w ("\\w+");
  for (std::sregex_iterator i (s.begin (), s.end (), w), e; i != e; ++i) std::cout << i->position () << i->str () << ' ';
  std::cout << std::regex_replace (s, std::regex ("(t)(\\w)"), "$2$1") << '\n';
  try { std::regex b ("a("); } catch (const std::regex_error &e) { std::cout << (e.code () == std::regex_constants::error_paren) << '\n'; }
  std::cout << std::regex_match (L"hello", std::wregex (L"[a-z]+")) << std::regex_match (L"HELLO", std::wregex (L"[[:lower:]]+", std::regex::icase)) << '\n';
}
