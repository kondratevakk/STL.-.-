#pragma once
#include <filesystem>
#include <functional>
#include <iostream>
#include <optional>
#include <vector>
#include <sstream>
#include <fstream>
#include <cctype>
#include <format>
#include <algorithm>
#include <memory>
#include <unordered_map>
#include <iterator>

template <typename Key, typename Value>
struct KV {
    Key key;
    Value value;
    using value_type = Value;
};

template <typename Base, typename Joined>
struct JoinResult {
    Base base;
    std::optional<Joined> joined;

    bool operator==(const JoinResult& other) const {
        return base == other.base && joined == other.joined;
    }
};

class Dir {
private:
    std::filesystem::path path;
    bool recursive;

public:
    Dir(const char* p, bool r) : path(p), recursive(r) {
        if (!std::filesystem::is_directory(path)) {
            throw std::runtime_error("!");
        }
    }

    class Iterator {
    public:
        using iterator_category = std::input_iterator_tag;
        using value_type = std::filesystem::directory_entry;
        using difference_type = std::ptrdiff_t;
        using pointer = const value_type*;
        using reference = const value_type&;

        std::filesystem::directory_iterator dir_it;
        std::filesystem::recursive_directory_iterator rec_it;
        bool is_recursive;

        Iterator(bool recursive, const std::filesystem::path& p)
            : is_recursive(recursive) {
            if (is_recursive) {
                rec_it = std::filesystem::recursive_directory_iterator(p);
            } else {
                dir_it = std::filesystem::directory_iterator(p);
            }
        }

        Iterator(bool recursive) : is_recursive(recursive) {}

        Iterator& operator++() {
            if (is_recursive) {
                ++rec_it;
            } else {
                ++dir_it;
            }
            return *this;
        }

        value_type operator*() const {
            return is_recursive ? *rec_it : *dir_it;
        }

        bool operator!=(const Iterator& other) const {
            return is_recursive ? rec_it != other.rec_it : dir_it != other.dir_it;
        }

        bool operator==(const Iterator& other) const {
            return !(*this != other);
        }
    };

    Iterator begin() const {
        return Iterator(recursive, path); 
    }

    Iterator end() const {
        return Iterator(recursive); 
    }
};

template <typename It>
class OpenFilesAdapter {
    It begin_;
    It end_;

public:
    OpenFilesAdapter(It begin, It end) : begin_(begin), end_(end) {}

    class Iterator {
        It current;
        It end;
        mutable std::optional<std::ifstream> current_file;

        void open_file() const {
            if (current != end && !current_file) {
                current_file.emplace((*current).path());
                if (!current_file->is_open()) {
                    throw std::runtime_error("Cannot open file: " + (*current).path().string());
                }
            }
        }

    public:
        Iterator(It it, It end_it) : current(it), end(end_it) {}

        Iterator(const Iterator& other) 
            : current(other.current), end(other.end) {
            if (other.current_file) {
                open_file();
            }
        }

        Iterator& operator=(const Iterator& other) {
            if (this != &other) {
                current = other.current;
                end = other.end;
                current_file.reset();
                if (other.current_file) {
                    open_file();
                }
            }
            return *this;
        }

        Iterator& operator++() {
            current_file.reset();
            ++current;
            return *this;
        }

        std::ifstream& operator*() const {
            open_file();
            return *current_file;
        }

        bool operator==(const Iterator& other) const {
            return current == other.current;
        }

        bool operator!=(const Iterator& other) const {
            return !(*this == other);
        }
    };

    Iterator begin() { 
        return Iterator(begin_, end_); 
    }
    Iterator end() { 
        return Iterator(end_, end_); 
    }
};

inline auto OpenFiles() {
    return [](auto&& range) {
        return OpenFilesAdapter(range.begin(), range.end());
    };
}

template <typename Stream>
class OutAdapter {
    Stream& stream;

   public:
    OutAdapter(Stream& s) : stream(s) {}

    template <typename Range>
    Range operator()(Range&& range) {
        for (auto&& item : range) {
            stream << item << '\n';
        }
        return std::forward<Range>(range);
    }
};

template <typename T>
inline auto Out(T& stream) {
    return [&stream](auto&& range) {
        OutAdapter<decltype(stream)> adapter(stream);
        adapter(std::forward<decltype(range)>(range));
        return range;
    };
}

template <typename It, typename Log>
class FilterAdapter {
    It begin_;
    It end_;
    Log log_;

   public:
    using value_type = typename std::iterator_traits<It>::value_type;

    FilterAdapter(It begin, It end, Log log) : begin_(begin), end_(end), log_(log) {}

    class Iterator {
        It current;
        It end;
        Log log;

        void skip () {
            while (current != end && !log(*current)) ++current;
        }

       public:
        using iterator_category = std::input_iterator_tag;
        using pointer = typename std::iterator_traits<It>::pointer;
        using reference = typename std::iterator_traits<It>::reference;
        using value_type = typename std::iterator_traits<It>::value_type;
        using difference_type = typename std::iterator_traits<It>::difference_type;

        Iterator(It it, It end_it, Log l) : current(it), end(end_it), log(l) {
            skip();
        }

        Iterator& operator++() {
            ++current;
            skip();
            return *this;
        }

        auto operator*() const { 
            return *current; 
        }
        bool operator!=(const Iterator& other) const {
            return current != other.current;
        }
        bool operator==(const Iterator& other) const {
            return current == other.current;
        }
    };

    Iterator begin() { return Iterator(begin_, end_, log_); }
    Iterator end() { return Iterator(end_, end_, log_); }
};

inline auto Filter(auto log) {
    return [=](auto&& range) {
        using RangeType = decltype(range);
        using ValueType = typename std::iterator_traits<decltype(range.begin())>::value_type;
        
        if constexpr (std::is_same_v<ValueType, std::filesystem::directory_entry>) {
            auto adapted_pred = [log](const auto& entry) { 
                return log(entry.path()); 
            };
            return FilterAdapter(range.begin(), range.end(), adapted_pred);
        } else {
            return FilterAdapter(range.begin(), range.end(), log);
        }
    };
}

template <typename T, typename F>
auto operator|(T&& value, F&& func) {
    return func(std::forward<T>(value));
}

template <typename Cont>
class AsDataFlowAdapter {

    const Cont& container;

   public:
    using value_type = typename Cont::value_type;

    explicit AsDataFlowAdapter(const Cont& c) : container(c) {}

    auto begin() const { return container.begin(); }
    auto end() const { return container.end(); }
};

inline auto AsDataFlow(auto&& cont) {
    return AsDataFlowAdapter<std::remove_reference_t<decltype(cont)>>(
        std::forward<decltype(cont)>(cont));
}

inline auto AsVector() {
    return [](auto&& range) {
        using value_type = typename std::decay_t<decltype(*std::begin(range))>;
        std::vector<value_type> res;

        for (auto&& item : range) {
            res.push_back(item);
        }
        return res;
    };
}

template <typename Stream, typename Del>
class WriteAdapter {
    Stream& stream;
    Del delim;

   public:
    WriteAdapter(Stream& s, Del d) : stream(s), delim(d) {}

    template <typename Range>
    void operator()(Range&& range) {
        bool b = true;
        for (auto&& it : range) {
            if (!b) { stream << delim; }
            stream << it;
            b = false;
        }
        if (!b) {
            stream << delim;
        }
    }
};

inline auto Write(auto& stream, auto delim) {
    return [&stream, delim](auto&& range) {
        WriteAdapter writeadap(stream, delim);
        writeadap(range);
        return range;
    };
}

template <typename It>
class DropNulloptAdapter {
    It begin_;
    It end_;

   public:
    DropNulloptAdapter(It begin, It end) : begin_(begin), end_(end) {}

    class Iterator {
        It current;
        It end;

        void skip() {
            while (current != end && !current->has_value())  {
                ++current;
            }
        }

       public:
        Iterator(It it, It end_it) : current(it), end(end_it) { 
            skip(); 
        }

        Iterator& operator++() {
            ++current;
            skip();
            return *this;
        }

        auto operator*() const { return **current; }

        bool operator!=(const Iterator& other) const {
            return current != other.current;
        }
    };

    Iterator begin() {
        return Iterator(begin_, end_); 
    }
    Iterator end() { 
        return Iterator(end_, end_); 
    }
};

inline auto DropNullopt() {
    return [](auto&& range) {
        return DropNulloptAdapter(range.begin(), range.end());
    };
}

template <typename T>
struct fill_buffer {
    void fill(std::string& buffer, const T& value) {
        std::ostringstream oss;
        oss << value;
        buffer = oss.str();
    }
};

template <>
struct fill_buffer<std::ifstream> {
    void fill(std::string& buffer, std::ifstream& file) {
        file.clear();
        file.seekg(0);
        buffer.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    }
};

template <>
struct fill_buffer<std::stringstream> {
    void fill(std::string& buffer, const std::stringstream& ss) {
        buffer = ss.str();  
    }
};

template <>
struct fill_buffer<std::string> {
    void fill(std::string& buffer, const std::string& str) {
        buffer = str;
    }
};

template <typename It, typename Del>
class SplitAdapter {
    It begin_;
    It end_;
    std::string delim_;

public:
    using value_type = std::string;

    SplitAdapter(It begin, It end, Del delim) : begin_(begin), end_(end), delim_(delim) {}

    class Iterator {
        It current;
        It end;
        std::string delim;
        std::string buffer;
        std::vector<std::string> chunks;
        size_t chunk_idx = 0;

        void fill_current_buffer() {
            if (current != end) {
                using CleanType = std::decay_t<decltype(*current)>;
                fill_buffer<CleanType> filler;
                filler.fill(buffer, *current);
            }
        }

        void split_buffer() {
            chunks.clear();
            if (buffer.empty()) {
                chunks.push_back("");
                return;
            }

            size_t start = 0;
            size_t end_pos = buffer.find(delim);
            while (end_pos != std::string::npos) {
                chunks.push_back(buffer.substr(start, end_pos - start));
                start = end_pos + delim.length();
                end_pos = buffer.find(delim, start);
            }
            chunks.push_back(buffer.substr(start));
        }

    public:
        Iterator(It it, It end_it, const std::string& d)
            : current(it), end(end_it), delim(d) {
            if (current != end) {
                fill_current_buffer();
                split_buffer();
            }
        }

        Iterator& operator++() {
            ++chunk_idx;
            if (chunk_idx >= chunks.size()) {
                ++current;
                chunk_idx = 0;
                if (current != end) {
                    fill_current_buffer();
                    split_buffer();
                }
            }
            return *this;
        }

        std::string operator*() const {
            return chunks[chunk_idx];
        }

        bool operator!=(const Iterator& other) const {
            return current != other.current || chunk_idx != other.chunk_idx;
        }
    };

    Iterator begin() { 
        return Iterator(begin_, end_, delim_); 
    }
    Iterator end() { 
        return Iterator(end_, end_, delim_); 
    }
};

inline auto Split(const auto& delim) {
    return [delim](auto&& range) {
        using DelType = std::decay_t<decltype(delim)>;
        return SplitAdapter<decltype(range.begin()), DelType>(range.begin(), range.end(), delim); 
    };
}

template <typename It, typename Func>
class TransformAdapter {
    It begin_;
    It end_;
    Func func_;

   public:
    TransformAdapter(It begin, It end, Func func) : begin_(begin), end_(end), func_(func) {}

    class Iterator {
        It current;
        It end;
        Func func;

       public:
        Iterator(It it, It end_it, Func f) : current(it), end(end_it), func(f) {}

        Iterator& operator++() {
            ++current;
            return *this;
        }

        auto operator*() const { 
            auto&& val = *current;
            return func(val); 
        }

        bool operator!=(const Iterator& other) const {
            return current != other.current;
        }
    };

    Iterator begin() { return Iterator(begin_, end_, func_); }
    Iterator end() { return Iterator(end_, end_, func_); }
};

inline auto Transform(auto func) {
    return [=](auto&& range) {
        return TransformAdapter(range.begin(), range.end(), func);
    };
}
template <typename It, typename In, typename Accum, typename Key>
class AggregateByKeyAdapter {
private:
    std::vector<std::pair<decltype(std::declval<Key>()(*std::declval<It>())), std::decay_t<In>>> result_;
public:
    AggregateByKeyAdapter(It begin, It end, In init, Accum accum, Key key_ext) {
        using KeyType = decltype(key_ext(*begin));
        using ValType = std::decay_t<In>;

        std::unordered_map<KeyType, ValType> aggreg;
        std::vector<KeyType> key_order;

        for (auto it = begin; it != end; ++it) {
            auto key = key_ext(*it);
            if (aggreg.find(key) == aggreg.end()) {
                aggreg[key] = init;
                key_order.push_back(key); 
            }
            accum(*it, aggreg[key]);
        }

        result_.reserve(aggreg.size());
        for (const auto& key : key_order) {
            result_.emplace_back(key, std::move(aggreg[key]));
        }
    }

    auto begin() const { return result_.begin(); }
    auto end() const { return result_.end(); }
};
inline auto AggregateByKey(auto init, auto accumulator, auto key_extractor) {
    return [=](auto&& range) { return AggregateByKeyAdapter(range.begin(), range.end(), init, accumulator, key_extractor);
    };
}
template <typename It>
class SplitExpectedAdapter {
    It begin_;
    It end_;

   public:
    struct UnexpectedFlow {
        It begin_;
        It end_;

        class Iterator {
            It current;
            It end;

            void skip() {
                while (current != end && (*current).has_value()) ++current;
            }

           public:
            Iterator(It it, It end_it) : current(it), end(end_it) {
                skip();
            }

            Iterator& operator++() {
                ++current;
                skip();
                return *this;
            }

            std::string operator*() const {
				const auto& opt = *current;
				if (!opt.has_value()) {
					return opt.error();
				}
				return "";
			}

            bool operator!=(const Iterator& other) const {
                return current != other.current;
            }
        };

        Iterator begin() { return Iterator(begin_, end_); }
        Iterator end() { return Iterator(end_, end_); }
    };

    struct ExpectedFlow {
        It begin_, end_;

        class Iterator {
            It current;
            It end;

            void skip() {
                while (current != end && !(*current).has_value()) ++current;
            }

           public:
            Iterator(It it, It end_it) : current(it), end(end_it) {
                skip();
            }

            Iterator& operator++() {
                ++current;
                skip();
                return *this;
            }

            auto operator*() const { 
                return (*current).value();
            }

            bool operator!=(const Iterator& other) const {
                return current != other.current;
            }
        };

        Iterator begin() { return Iterator(begin_, end_); }
        Iterator end() { return Iterator(end_, end_); }
    };

    SplitExpectedAdapter(It begin, It end) : begin_(begin), end_(end) {}

    auto Split() {
        return std::make_pair(UnexpectedFlow{begin_, end_}, ExpectedFlow{begin_, end_});
    }
};

inline auto SplitExpected() {
    return [](auto&& range) {
        return SplitExpectedAdapter<decltype(range.begin())>(range.begin(), range.end()) .Split();
    };
}

inline auto SplitExpected(auto /*func*/) {
    return [](auto&& range) {
        return SplitExpectedAdapter<decltype(range.begin())>(range.begin(), range.end()).Split();
    };
}

template <typename SecondIter, typename FirstIter, typename SecondKey, typename FirstKey>
class JoinAdapter {
    SecondIter second_begin_;
    SecondIter second_end_;
    FirstIter first_begin_;
    FirstIter first_end_;
    SecondKey second_key_;
    FirstKey first_key_;

    using SecondType = typename std::iterator_traits<SecondIter>::value_type;
    using FirstType = typename std::iterator_traits<FirstIter>::value_type;
    using ResultType = JoinResult<SecondType, FirstType>;
    std::vector<ResultType> result_;

   public:
    JoinAdapter(SecondIter second_begin, SecondIter second_end, FirstIter first_begin, FirstIter first_end, SecondKey second_key, FirstKey first_key)
    : second_begin_(second_begin), second_end_(second_end), first_begin_(first_begin),first_end_(first_end), second_key_(second_key), first_key_(first_key) {
        std::unordered_multimap<decltype(first_key_(*first_begin_)), FirstType> map;
        for (auto it = first_begin_; it != first_end_; ++it) {
            map.emplace(first_key_(*it), *it);
        }
        for (auto second_it = second_begin_; second_it != second_end_; ++second_it) {
            auto second_val = *second_it;
            auto key = second_key_(second_val);
            auto range = map.equal_range(key);

            if (range.first != range.second) {
                for (auto first_it = range.first; first_it != range.second; ++first_it) {
                    result_.emplace_back(ResultType{second_val, first_it->second});
                }
            } else {
                result_.emplace_back(ResultType{second_val, std::nullopt});
            }
        }
    }

    auto begin() const { return result_.begin(); }
    auto end() const { return result_.end(); }
};

template <typename LeftIter, typename RightIter>
class JoinKVAdapter {
    LeftIter left_begin_;
    LeftIter left_end_;
    RightIter right_begin_;
    RightIter right_end_;

    using LeftKV = typename std::iterator_traits<LeftIter>::value_type;
    using RightKV = typename std::iterator_traits<RightIter>::value_type;
    using ResultType =
        JoinResult<typename LeftKV::value_type, typename RightKV::value_type>;

    std::vector<ResultType> result_;

   public:
    JoinKVAdapter(LeftIter left_begin, LeftIter left_end, RightIter right_begin, RightIter right_end) : left_begin_(left_begin), left_end_(left_end), right_begin_(right_begin), right_end_(right_end) {
        std::unordered_multimap<decltype(RightKV::key), typename RightKV::value_type> right_map;
        for (auto it = right_begin_; it != right_end_; ++it) {
            right_map.emplace(it->key, it->value);
        }

        for (auto left_it = left_begin_; left_it != left_end_; ++left_it) {
            auto left_val = left_it->value;
            auto key = left_it->key;
            auto range = right_map.equal_range(key);

            if (range.first != range.second) {
                for (auto right_it = range.first; right_it != range.second;
                     ++right_it) {
                    result_.emplace_back(
                        ResultType{left_val, right_it->second});
                }
            } else {
                result_.emplace_back(ResultType{left_val, std::nullopt});
            }
        }
    }

    auto begin() const { return result_.begin(); }
    auto end() const { return result_.end(); }
};

auto Join(auto&& right_range) {
    return [right_range = std::forward<decltype(right_range)>(right_range)]( auto&& left_range) {
        using LeftIter = decltype(left_range.begin());
        using RightIter = decltype(right_range.begin());
        return JoinKVAdapter<LeftIter, RightIter>( left_range.begin(), left_range.end(), right_range.begin(), right_range.end());
    };
}

template <typename RightRange, typename LeftKey, typename RightKey>
auto Join(RightRange&& right_range, LeftKey left_key, RightKey right_key) {
    return [right_range = std::forward<RightRange>(right_range), left_key = std::move(left_key), right_key = std::move(right_key)](auto&& left_range) {
        using LeftIter = decltype(left_range.begin());
        using RightIter = decltype(right_range.begin());
        return JoinAdapter<LeftIter, RightIter, LeftKey, RightKey>(
            left_range.begin(), left_range.end(), right_range.begin(),
            right_range.end(), left_key, right_key);
    };
}
