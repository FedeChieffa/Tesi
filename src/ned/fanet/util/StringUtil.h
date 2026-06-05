#ifndef UTIL_STRINGUTIL_H_
#define UTIL_STRINGUTIL_H_

#pragma once
#include <string>
#include <vector>
#include <sstream>

inline std::vector<std::string> split(const std::string& s, char delim=',') {
    std::vector<std::string> out; std::stringstream ss(s); std::string item;
    while (std::getline(ss, item, delim)) if(!item.empty()) out.push_back(item);
    return out;
}

inline bool topicMatch(const std::string& sub, const std::string& topic) {
    if (sub.size()>=2 && sub.substr(sub.size()-2)=="/#") {
        std::string pref = sub.substr(0, sub.size()-2);
        return topic.rfind(pref, 0) == 0;
    }
    return sub == topic;
}

#endif /* UTIL_STRINGUTIL_H_ */
