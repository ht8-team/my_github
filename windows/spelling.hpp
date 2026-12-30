#pragma once
#include "commit_spelling.hpp"
#include <spellcheck.h>

namespace winspelling {
using Microsoft::WRL::ComPtr;
struct Mark {
    int field;
    mygh::spelling::Word word;
    std::vector<std::wstring> choices;
};
struct Result {
    std::wstring language;
    std::vector<Mark> marks;
    bool limited=false;
};
using Input=std::vector<std::pair<int,std::vector<mygh::spelling::Word>>>;
inline Result inspect(const Input& input) {
    if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))return {};
    struct Apartment {~Apartment(){CoUninitialize();}} apartment;
    ComPtr<ISpellCheckerFactory> factory;
    if(FAILED(CoCreateInstance(__uuidof(SpellCheckerFactory),nullptr,CLSCTX_INPROC_SERVER,
                               IID_PPV_ARGS(factory.GetAddressOf()))))return {};
    wchar_t locale[LOCALE_NAME_MAX_LENGTH]{};
    GetUserDefaultLocaleName(locale,LOCALE_NAME_MAX_LENGTH);
    Result result;
    ComPtr<ISpellChecker> checker;
    for(const wchar_t* tag:{static_cast<const wchar_t*>(locale),L"en-US",L"en-GB"}) {
        BOOL ok=FALSE;
        if(_wcsnicmp(tag,L"en-",3) || FAILED(factory->IsSupported(tag,&ok)) || !ok)continue;
        if(SUCCEEDED(factory->CreateSpellChecker(tag,checker.ReleaseAndGetAddressOf())) && checker) {
            result.language=tag;break;
        }
    }
    if(result.language.empty())return {};
    for(auto& [field,words]:input) {
        if(words.size()==256)result.limited=true;
        for(auto& word:words) {
            ComPtr<IEnumSpellingError> errors;
            if(FAILED(checker->Check(word.value.c_str(),errors.GetAddressOf())) || !errors)return {};
            ComPtr<ISpellingError> error;
            auto status=errors->Next(error.GetAddressOf());
            if(FAILED(status))return {};
            if(!error)continue;
            ULONG first=0,length=0;
            CORRECTIVE_ACTION action{};
            if(FAILED(error->get_StartIndex(&first)) || FAILED(error->get_Length(&length)) ||
                first || length!=word.value.size() || FAILED(error->get_CorrectiveAction(&action)))continue;
            Mark mark{field,word,{}};
            auto add=[&](LPWSTR raw) {
                std::unique_ptr<wchar_t,decltype(&CoTaskMemFree)> owned(raw,CoTaskMemFree);
                if(raw && mygh::spelling::suggestion(raw) && word.value!=raw &&
                   std::find(mark.choices.begin(),mark.choices.end(),raw)==mark.choices.end())mark.choices.emplace_back(raw);
            };
            if(action==CORRECTIVE_ACTION_REPLACE) {
                LPWSTR replacement=nullptr;
                if(SUCCEEDED(error->get_Replacement(&replacement)))add(replacement);
            } else if(action==CORRECTIVE_ACTION_GET_SUGGESTIONS) {
                ComPtr<IEnumString> choices;
                if(SUCCEEDED(checker->Suggest(word.value.c_str(),choices.GetAddressOf())) && choices) {
                    LPWSTR raw=nullptr;
                    for(int n=0;n<8 && mark.choices.size()<5 && choices->Next(1,&raw,nullptr)==S_OK;++n)add(raw);
                }
            } else continue;
            result.marks.push_back(std::move(mark));
            if(result.marks.size()==32){result.limited=true;return result;}
        }
    }
    return result;
}
}
