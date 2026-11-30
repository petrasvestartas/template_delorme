#include "wood_session.h"
#include "src/templates/delorme/delorme.h"

using namespace laika_cpp;
using namespace wood_session;

/// Delorme's roofs from one guide each, side by side: semicircular, pointed, basket-handle, composite, straight boards and dome.
int main() {

    const std::vector<std::pair<std::string, wood_delorme::DelormeGuide>> roofs = {
        {"semicircular", wood_delorme::DelormeGuide::semicircular()},
        {"pointed", wood_delorme::DelormeGuide::pointed()},
        {"basket_handle", wood_delorme::DelormeGuide::basket_handle()},
        {"composite", wood_delorme::DelormeGuide::composite()},
        {"straight_boards", wood_delorme::DelormeGuide::straight_boards()},
        {"dome", wood_delorme::DelormeGuide::dome()},
    };

    WoodSession scene("templates_delorme_1_roofs");
    for (size_t i = 0; i < roofs.size(); i++) {
        wood_delorme::DelormeGuide guide = roofs[i].second;
        guide.arches = guide.plan == wood_delorme::DelormeGuide::RADIAL ? 8 : 4;
        guide.origin = Point(10000.0 * static_cast<double>(i % 3), -10000.0 * static_cast<double>(i / 3), 0.0);
        const wood_delorme::Delorme roof(guide, roofs[i].first);
        scene.graft(roof, scene.add_group(roofs[i].first));
        std::cout << fmt::format("{}: {} elements\n", roofs[i].first, roof.objects.elements->size());
    }
    scene.pb_dump(pb_path("live"));
    return 0;
}

/*
|||||||| DESCRIPTION ||||||||
Philibert de l'Orme's roofs of short boards (Nouvelles inventions pour bien bastir et a petits fraiz, 1561), each a Delorme session from one guide, side by side: each a short bay of four arches, a dome of eight meridians, so every piece reads: his ordinary semicircular roof of 6 m on arches 2 pieds apart, two plies of boards 4 pieds x 8 pouces x 1 pouce sawn to the curve with their joints half a board apart; a pointed (tiers-point) roof of three plies; a basket-handle ceiling after the hall at Limours; the composite section, a semicircle inside a pointed roof on one wall plate; a pointed roof of straight boards, each a single chord; and a dome of meridians up to an open crown. Every arch stands on a straight wall plate with each foot pinned on it; straight liernes 4 x 1 pouce run in a checkerboard, each through a mortise in every board it crosses and keyed on both faces of every arch, two pegs through the plies beside it.

|||||||| DIRECTORY ||||||||
cd wood_research/wood

|||||||| CMAKE CONFIGURE ||||||||
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release

|||||||| CMAKE BUILD && RUN && CLOUDFLARE ||||||||
cmake --build build --target templates_delorme_1_roofs --parallel 6 && ./build/templates_delorme_1_roofs && ../bash/publish-scene.sh --target templates_delorme_1_roofs

|||||||| WORKFLOW ||||||||
examples/templates_delorme_1_roofs.cpp
 |
 |-- wood_delorme::Delorme(DelormeGuide::<roof>())      src/templates/delorme/delorme.cpp
 |    |-- add_arches, add_plates, add_liernes           boards, wall plates and feet pins, liernes
 |    '-- add_crossings                                 JointBeamElement::keyed_lierne at every lierne and arch
 |-- graft(roof, add_group(<roof>))                     each roof its own group in one scene
 '-- pb_dump(pb_path("live"))                    data/output/pb/live.pb, the file the viewer watches

|||||||| VIEW ||||||||
https://petrasvestartas.github.io/laika/
*/
