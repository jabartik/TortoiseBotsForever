#pragma once

#include <cstdarg>
#include <string>
#include <iosfwd>
#include <set>
#include <list>
#include <map>
#include <string_view>
#include <memory>
#include <mutex>
#include <typeindex>
#include <vector>
#include "playerbot/ChatLinkScan.h"
#include "host/TbTurnCostPure.h"

namespace ai
{
    class Qualified
    {
    public:
        Qualified() {};
        Qualified(const std::string& qualifier) : qualifier(qualifier) {}
        Qualified(int32 qualifier1) { Qualify(qualifier1); }

    public:
        virtual void Qualify(int32 qualifier) { std::ostringstream out; out << qualifier; this->qualifier = out.str(); }
        virtual void Qualify(const std::string& qualifier) { this->qualifier = qualifier; }
        std::string getQualifier() const { return qualifier; }
        std::string GetQualifier() const { return getQualifier(); }
        void Reset() { qualifier.clear(); }

        static std::string MultiQualify(const std::vector<std::string>& qualifiers, const std::string& separator, const std::string_view brackets = "{}")
        {
            std::stringstream out;
            for (size_t i = 0; i < qualifiers.size(); i++)
            {
                const std::string& qualifier = qualifiers[i];
                if (i == qualifiers.size() - 1)
                {
                    out << qualifier;
                }
                else
                {
                    out << qualifier << separator;
                }
            }

            if (brackets.empty())
            {
                return out.str();
            }
            else
            {
                return brackets[0] + out.str() + brackets[1];
            }
        }

        static std::vector<std::string> getMultiQualifiers(const std::string& qualifier1, const std::string& separator, const std::string_view brackets = "{}")
        {
            std::vector<std::string> result;

            std::string view = qualifier1;

            if(view.find(brackets[0]) == 0)
                view = qualifier1.substr(1, qualifier1.size()-2);

            size_t last = 0;
            size_t next = 0;

            if (view.find(brackets[0]) == std::string::npos)
            {
                while ((next = view.find(separator, last)) != std::string::npos)
                {

                    result.push_back((std::string)view.substr(last, next - last));
                    last = next + separator.length();
                }

                result.push_back(view.substr(last));
            }
            else
            {
                int level = 0;   // not int8: a long run of '{' in chat text wrapped it
                std::string sub;
                while (next < view.size())
                {
                    if (view[next] == brackets[0])
                        level++;
                    else if (view[next] == brackets[1])
                        level--;
                    else if (!level && view.substr(next, separator.size()) == separator)
                    {
                        result.push_back(sub);
                        sub.clear();
                        next += separator.size();
                        continue;
                    }

                    sub += view[next];

                    next++;
                }

                result.push_back(sub);
            }

            return result;
        }

        static bool isValidNumberString(const std::string& str)
        {
            bool valid = !str.empty();
            if (valid)
            {
                // Check for sign character at the beginning
                size_t start = 0;
                if (str[0] == '+' || str[0] == '-')
                {
                    start = 1;
                }

                // Loop through each character to check if it's a digit
                for (size_t i = start; i < str.size(); ++i)
                {
                    if (!std::isdigit(str[i]))
                    {
                        // Non-numeric character found
                        valid = false;
                        break;
                    }
                }
            }

            return valid;
        }

        static int32 getMultiQualifierInt(const std::string& qualifier1, uint32 pos, const std::string& separator)
        {
            std::vector<std::string> qualifiers = getMultiQualifiers(qualifier1, separator);
            if (qualifiers.size() > pos && isValidNumberString(qualifiers[pos]))
            {
                int32 value = 0;
                if (ai::chatlink::ParseSigned(qualifiers[pos], value))   // no std::stoi: a long digit run in chat text threw
                    return value;
            }

            return 0;
        }

        static std::string getMultiQualifierStr(const std::string& qualifier1, uint32 pos, const std::string& separator)
        {
            std::vector<std::string> qualifiers = getMultiQualifiers(qualifier1, separator);
            return (qualifiers.size() > pos) ? qualifiers[pos] : "";
        }

    protected:
        std::string qualifier;
    };

    template <class T>
    class NamedObjectFactory
    {
    protected:
        using ActionCreator = std::function<T* (PlayerbotAI* ai)>;
        // std::less<> lets Create() look a name up by string_view without building a std::string.
        using CreatorMap = std::map<std::string, ActionCreator, std::less<>>;
        // Filled by the constructor only. ShareCreators() then swaps it for the copy every object of this type
        // shares, so it is empty afterwards: read through CreatorTable().
        CreatorMap creators;

    private:
        CreatorMap const* sharedCreators = nullptr;

        // The same names bound to the same creators. A lambda is told apart by its type, a plain function by its address.
        static bool SameCreators(CreatorMap const& a, CreatorMap const& b)
        {
            if (a.size() != b.size())
                return false;

            for (auto i = a.begin(), j = b.begin(); i != a.end(); ++i, ++j)
            {
                if (i->first != j->first || i->second.target_type() != j->second.target_type())
                    return false;

                auto const* f = i->second.template target<T* (*)(PlayerbotAI*)>();
                auto const* g = j->second.template target<T* (*)(PlayerbotAI*)>();
                if (f && g && *f != *g)
                    return false;
            }
            return true;
        }

    public:
        virtual ~NamedObjectFactory() = default;

        CreatorMap const& CreatorTable() const { return sharedCreators ? *sharedCreators : creators; }

        // Every bot's factory of one type holds the same name -> creator map: keep one constant copy per type for
        // the whole server. Called when the factory joins a list, so after its constructor has filled the map.
        // The copies are never freed (no destruction order to get wrong).
        void ShareCreators()
        {
            static std::mutex mutex;
            static auto* tables = new std::multimap<std::type_index, std::unique_ptr<CreatorMap const>>();

            std::lock_guard<std::mutex> guard(mutex);
            if (sharedCreators)
                return;

            std::type_index const type(typeid(*this));
            auto const range = tables->equal_range(type);
            for (auto it = range.first; it != range.second && !sharedCreators; ++it)
                if (SameCreators(*it->second, creators))
                    sharedCreators = it->second.get();

            if (!sharedCreators)
                sharedCreators = tables->emplace(type, std::make_unique<CreatorMap const>(std::move(creators)))->second.get();

            CreatorMap().swap(creators);
        }

        T* Create(std::string_view name, PlayerbotAI* ai)
        {
            std::string_view nameView = name;
            std::string_view qualifierView;

            if (size_t pos = nameView.find("::"); pos != std::string::npos)
            {
                qualifierView = nameView.substr(pos + 2);
                nameView = nameView.substr(0, pos);
            }

            CreatorMap const& table = CreatorTable();
            auto it = table.find(nameView);
            if (it == table.end())
                return nullptr;

            T* object = it->second(ai);
            if (object == nullptr)
                return nullptr;

            if (!qualifierView.empty())
            {
                if (auto* q = dynamic_cast<Qualified*>(object))
                    q->Qualify(std::string(qualifierView));
            }

            return object;
        }

        void GetSupportedKeys(std::set<std::string>& keys) const
        {
            for (const auto& entry : CreatorTable())
                keys.insert(entry.first);
        }
    };


    template <class T>
    class NamedObjectContext : public NamedObjectFactory<T>
    {
    public:
        NamedObjectContext(bool shared = false, bool supportsSiblings = false) :
            NamedObjectFactory<T>(), shared(shared), supportsSiblings(supportsSiblings) {}

        // By string_view with a single map lookup on the hit path: this runs once per context for every
        // by-name lookup of every bot turn, so a by-value std::string and three map walks per call add up.
        T* Create(std::string_view name, PlayerbotAI* ai, turncost::Turn* turnCost = nullptr)
        {
            auto it = created.find(name);
            if (it != created.end())
                return it->second;

            T* object = NamedObjectFactory<T>::Create(name, ai);
            created.emplace(std::string(name), object);
            if (turnCost && object)
                ++turnCost->counts.lookupNew;
            return object;
        }

        ~NamedObjectContext() override
        {
            Clear();
        }

        void Clear()
        {
            for (typename std::map<std::string, T*>::iterator i = created.begin(); i != created.end(); i++)
            {
                if (i->second)
                    delete i->second;
            }

            created.clear();
        }

        void Erase(std::string_view name)
        {
            auto it = created.find(name);
            if (it != created.end())
            {
                delete it->second;
                created.erase(it);
            }
        }

        void Update()
        {
            for (typename std::map<std::string, T*>::iterator i = created.begin(); i != created.end(); i++)
            {
                if (i->second)
                    i->second->Update();
            }
        }

        template<class Predicate>
        void ResetIf(Predicate const& matches)
        {
            for (typename std::map<std::string, T*>::iterator i = created.begin(); i != created.end(); i++)
            {
                if (i->second && matches(*i->second))
                    i->second->Reset();
            }
        }

        void Reset() { ResetIf([](T const&) { return true; }); }

        bool IsShared() { return shared; }
        bool IsSupportsSiblings() { return supportsSiblings; }

        bool IsCreated(std::string_view name) { return created.find(name) != created.end(); }

        std::set<std::string> GetCreated()
        {
            std::set<std::string> keys;
            for (typename std::map<std::string, T*>::iterator it = created.begin(); it != created.end(); it++)
                keys.insert(it->first);
            return keys;
        }

    protected:
        // std::less<> lets every lookup take a string_view without building a key string.
        std::map<std::string, T*, std::less<>> created;
        bool shared;
        bool supportsSiblings;
    };

    template <class T> class NamedObjectContextList
    {
    public:
        virtual ~NamedObjectContextList()
        {
            for (typename std::list<NamedObjectContext<T>*>::iterator i = contexts.begin(); i != contexts.end(); i++)
            {
                NamedObjectContext<T>* context = *i;
                if (!context->IsShared())
                    delete context;
            }
        }

        void Add(NamedObjectContext<T>* context)
        {
            context->ShareCreators();
            contexts.push_back(context);
            // A new context may answer a name the earlier ones did not: resolve again from the start.
            lookupCache.clear();
        }

        // The first context that knows the name wins, as before. The answer is remembered by name, so a bot's turn
        // does one lookup instead of one ordered-map walk per context for each AI_VALUE / trigger / action.
        // The result is the same object: the contexts before the winner have cached their miss (a null entry in
        // `created`) and keep answering null until Erase, which drops the remembered answer too. Objects of a shared
        // context are never remembered: another bot's Erase may delete them without passing through this list.
        T* GetObject(std::string_view name, PlayerbotAI* ai, turncost::Turn* turnCost = nullptr)
        {
            if (turnCost)
                ++turnCost->counts.lookups;
            auto const hit = lookupCache.find(name);
            if (hit != lookupCache.end())
                return hit->second;
            for (typename std::list<NamedObjectContext<T>*>::iterator i = contexts.begin(); i != contexts.end(); i++)
            {
                T* object = (*i)->Create(name, ai, turnCost);
                if (object)
                {
                    if (!(*i)->IsShared())
                        lookupCache.emplace(std::string(name), object);
                    return object;
                }
            }
            return NULL;
        }

        void Update()
        {
            for (typename std::list<NamedObjectContext<T>*>::iterator i = contexts.begin(); i != contexts.end(); i++)
            {
                if (!(*i)->IsShared())
                    (*i)->Update();
            }
        }

        template<class Predicate>
        void ResetIf(Predicate const& matches)
        {
            for (typename std::list<NamedObjectContext<T>*>::iterator i = contexts.begin(); i != contexts.end(); i++)
                (*i)->ResetIf(matches);
        }

        void Reset() { ResetIf([](T const&) { return true; }); }

        std::set<std::string> GetSiblings(const std::string& name)
        {
            std::set<std::string> siblings;
            for (typename std::list<NamedObjectContext<T>*>::iterator i = contexts.begin(); i != contexts.end(); i++)
            {
                if ((*i)->IsSupportsSiblings())
                {
                    std::set<std::string> supported;
                    (*i)->GetSupportedKeys(supported);
                    std::set<std::string>::iterator found = supported.find(name);
                    if (found != supported.end())
                    {
                        supported.erase(found);
                        siblings.insert(supported.begin(), supported.end());
                    }
                }
            }

            return siblings;
        }

        void GetSupportedKeys(std::set<std::string>& keys) const
        {
            for (typename std::list<NamedObjectContext<T>*>::const_iterator i = contexts.begin(); i != contexts.end(); i++)
            {
                (*i)->GetSupportedKeys(keys);
            }
        }

        bool IsCreated(std::string_view name) const
        {
            for (typename std::list<NamedObjectContext<T>*>::const_iterator i = contexts.begin(); i != contexts.end(); i++)
            {
                if ((*i)->IsCreated(name))
                    return true;
            }
            return false;
        }

        std::set<std::string> GetCreated()
        {
            std::set<std::string> result;

            for (typename std::list<NamedObjectContext<T>*>::iterator i = contexts.begin(); i != contexts.end(); i++)
            {
                std::set<std::string> createdKeys = (*i)->GetCreated();

                for (std::set<std::string>::iterator j = createdKeys.begin(); j != createdKeys.end(); j++)
                    result.insert(*j);
            }
            return result;
        }

        void Erase(std::string_view name)
        {
            auto const cached = lookupCache.find(name);
            if (cached != lookupCache.end())
                lookupCache.erase(cached);
            for (typename std::list<NamedObjectContext<T>*>::iterator i = contexts.begin(); i != contexts.end(); i++)
            {
                (*i)->Erase(name);
            }
        }

    private:
        std::list<NamedObjectContext<T>*> contexts;
        // GetObject's remembered answers (non-shared contexts only); see GetObject.
        // std::less<> lets a lookup take the caller's string_view without building a key string.
        std::map<std::string, T*, std::less<>> lookupCache;
    };

    template <class T>
    class NamedObjectFactoryList
    {
    public:
        void Add(std::unique_ptr<NamedObjectFactory<T>> factory)
        {
            factory->ShareCreators();
            factories.emplace_back(std::move(factory));
        }

        void Add(NamedObjectFactory<T>* factory)
        {
            factory->ShareCreators();
            factories.emplace_back(factory);
        }

        T* GetObject(std::string_view name, PlayerbotAI* ai)
        {
            for (auto it = factories.rbegin(); it != factories.rend(); ++it)
            {
                if (T* obj = (*it)->Create(name, ai))
                    return obj;
            }
            return nullptr;
        }

    private:
        std::vector<std::unique_ptr<NamedObjectFactory<T>>> factories;
    };
};

using ai::Qualified;
using ai::NamedObjectFactory;
using ai::NamedObjectContext;
using ai::NamedObjectContextList;
using ai::NamedObjectFactoryList;
