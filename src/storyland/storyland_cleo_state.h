#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

struct StorylandCleoMenu {
    bool open=false;
    uint32_t flags=0;
    std::string title,closeLabel;
    std::vector<std::string> items;
    int32_t active=0;
    int32_t pending=-1;
    const void* owner=nullptr;
};

struct StorylandCleoSharedState {
    std::map<int32_t,int32_t> mutexVariables;
    StorylandCleoMenu menu;
};
