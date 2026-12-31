// Included in Desktop. Keep the display projection separate from immutable
// tag objects passed to Git, and remove only the object we actually observed.
Json pendingTagTargets() const {
    return repoLibrary.pendingTags(path,origin.value("repo",""),checkout);
}
bool forgetTagTargets(HWND h,const Json& targets) {
    if(targets.empty())return true;
    auto repo=origin.value("repo","");
    if(!editLibrary(h,[&](auto& list){list.forgetTags(path,repo,checkout,targets);}))return false;
    for(const auto& [name,target]:targets.items()) {
        auto it=localView.pendingTags.find(name);
        if(it!=localView.pendingTags.end() && it->at("target")==target)localView.pendingTags.erase(it);
    }
    listTips.clear();InvalidateRect(GetDlgItem(h,ITEMS),nullptr,FALSE);
    return true;
}
void restorePendingTags(HWND h,const Json& tags) {
    auto stale=pendingTagTargets();
    if(stale.empty())return;
    for(const auto& tag:tags) {
        const auto& name=tag.at("name").get_ref<const std::string&>();
        auto it=stale.find(name);
        if(it==stale.end() || *it!=tag.at("target"))continue;
        localView.pendingTags[name]=tag;
        stale.erase(it);
    }
    // The history snapshot includes every local tag even on a short page.
    // Do not discard a tag added by another window after our snapshot.
    forgetTagTargets(h,stale);
}
bool canPublishPending() const {
    return localMode && localLog && !localView.choosing && !localView.detached &&
        !task.valid() && !fetching.job && selected>=0 && !accounts.at(selected).contains("sshRepo") &&
        origin.contains("repo") && checkout.is_object() && !localView.pendingTags.empty();
}
