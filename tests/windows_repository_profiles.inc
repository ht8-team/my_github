void requireRepositoryProfile(bool ok,int line) {
    if(!ok){std::cerr<<"Repository profile menu failed at "<<line<<std::endl;std::exit(496);}
}
// Use native menu command IDs, then discard the HMENU before passing the
// selection on to the same account and worktree dialogs as a user click.
RepositoryProfile profileFromMenu(const std::string& folder,int target,bool toolbar) {
    auto check=requireRepositoryProfile;
    RepositoryMenu popup{folder};
    auto menu=popup.build(toolbar);
    HMENU sub{};
    for(int i=0;i<GetMenuItemCount(menu);++i) {
        auto child=GetSubMenu(menu,i);
        if(child && GetMenuState(child,REPO_ACCOUNT,MF_BYCOMMAND)==MF_ENABLED)sub=child;
    }
    check(sub && GetMenuItemID(sub,0)==RepositoryMenu::first && !popup.profiles.contains(RepositoryMenu::first),__LINE__);
    auto current=GetMenuState(sub,0,MF_BYPOSITION);
    check((current&MF_CHECKED) && (current&MF_GRAYED),__LINE__);
    auto found=std::find_if(popup.profiles.begin(),popup.profiles.end(),
        [target](const auto& item){return item.second.index==target;});
    check(found!=popup.profiles.end() && GetMenuState(sub,found->first,MF_BYCOMMAND)==MF_ENABLED,__LINE__);
    wchar_t label[180]{};
    check(GetMenuStringW(sub,found->first,label,180,MF_BYCOMMAND)>0,__LINE__);
    std::wstring_view value(label);
    check(value.find(menuText(profileTitle(target)))!=value.npos &&
          (target<0 || value.find(RepositoryProfile::route(target))!=value.npos) &&
          value.find(L"proxy.example.invalid")==value.npos && value.find(L"private-note")==value.npos,__LINE__);
    auto row=found->second;
    DestroyMenu(menu);
    check(row.matches(folder) && !row.matches(folder+"-other") && row.id==profileId(target),__LINE__);
    return row;
}

void checkRepositoryProfiles(HWND h) {
    auto check=requireRepositoryProfile;
    auto path=desktop.path;
    int target=1-selected;
    auto choice=profileFromMenu(path,target,true);
    auto saved=accounts;
    accounts.at(target)["mode"]=choice.via==L"SOCKS5"?"http":"socks5";
    check(!choice.matches(path),__LINE__);
    switchRepositoryAccount(h,path,choice);
    check(text(h,STATUS).find(L"已变化")!=std::wstring::npos && selected!=target && !desktop.task.valid(),__LINE__);
    accounts=saved;
    accounts.at(target)["id"]="995";
    check(!choice.matches(path),__LINE__);
    accounts=saved;
    accounts.at(target)["sshRepo"]="demo/project";
    auto ssh=profileFromMenu(path,target,true);
    check(!choice.matches(path) && ssh.via.starts_with(L"SSH 只读"),__LINE__);
    accounts=saved;
    accounts.at(target)["login"]="team&A";
    accounts.at(target)["note"]="private-note";
    auto special=profileFromMenu(path,target,true);
    check(!choice.matches(path) && special.title==L"@team&A",__LINE__);
    for(int i=0;i<16;++i)accounts.push_back({{"id",std::to_string(400+i)},{"login","demo-"+std::to_string(i)}});
    RepositoryMenu large{path};
    auto menu=large.build(true);
    check(large.profiles.size()==RepositoryMenu::limit+1,__LINE__);
    DestroyMenu(menu);
    profileFromMenu(path,-1,true);
    accounts=saved;
    ++choice.opened;check(!choice.matches(path),__LINE__);
    --choice.opened;++choice.revision;check(!choice.matches(path),__LINE__);
    RepositoryMenu unavailable{path};
    menu=unavailable.build(false,true);
    check(unavailable.profiles.empty() && (GetMenuState(menu,REPO_ACCOUNT,MF_BYCOMMAND)&MF_GRAYED),__LINE__);
    DestroyMenu(menu);
    std::cout<<"PASS native repository profile menu, route labels, local profile, limits and stale targets"<<std::endl;
}
