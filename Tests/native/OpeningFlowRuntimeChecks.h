#pragma once
#include <functional>


void CheckOpeningFlows(std::function<bool(bool*)>& nestedPump);
