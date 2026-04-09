#ifndef COMMON_H
#define COMMON_H
#pragma once
#include <fstream>
#include <iostream>
#include <map>
#include <string>
#include <vector>

inline std::map<std::string, int> loadPatterns(const std::string& configFile) {
  std::map<std::string, int> patterns;
  std::ifstream file(configFile);
  if (!file.is_open()) {
    std::cerr << "Error opening configFile: " << configFile << std::endl;
    return patterns;
  }
  std::string line;
  while (std::getline(file, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (!line.empty()) patterns[line] = 0;
  }
  return patterns;
}

inline std::vector<std::string> findMalwarePatterns(
    const std::string& content, const std::map<std::string, int>& patterns) {
  std::vector<std::string> found;
  for (const auto& [pat, _] : patterns) {
    if (content.find(pat) != std::string::npos) {
      found.push_back(pat);
    }
  }
  return found;
}

#endif