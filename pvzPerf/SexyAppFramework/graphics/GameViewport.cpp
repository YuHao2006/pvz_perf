#include "GameViewport.h"

namespace Sexy {
bool SelectLandscapeUI(bool requested, bool mobile, int clientWidth, int clientHeight) {
    return requested && (!mobile || (clientWidth > 0 && clientHeight > 0 &&
        600LL * clientWidth >= static_cast<long long>(GameViewport::LandscapeMinimumWidth) * clientHeight));
}
GameViewport SelectGameViewport(int clientWidth,int clientHeight,bool landscape) {
    auto view=GameViewport::Fit(clientWidth,clientHeight);
    const int extra=view.width-800;
    const int preferredLeft = landscape
        ? std::max(std::min(extra, GameViewport::LandscapeMinimumWidth - 800), extra / 2)
        : std::clamp(extra - 100, 0, extra / 2);
    // Once a side exhausts its native artwork, use the remaining other side.
    const int left=std::clamp(preferredLeft,std::max(0,extra-GameViewport::MaximumRightExpansion),
        std::min(extra,GameViewport::MaximumLeftExpansion));
    view.left=-left;
    return view;
}
}
