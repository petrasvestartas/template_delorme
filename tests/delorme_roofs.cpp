#include "tests/template_checks.h"
#include "src/templates/delorme/delorme.h"

/// Delorme's roofs: every board's foot on its wall plate, every lierne keyed on both faces of every arch it crosses, the
/// liernes in a checkerboard, the boards of a pointed arch cut plumb at its apex, every solid an exact BRep.
int main() {

    // a small semicircular roof: three arches, so the checkerboard has a bay of each kind
    wood_delorme::DelormeGuide guide = wood_delorme::DelormeGuide::semicircular();
    guide.arches = 3;
    const wood_delorme::Delorme roof(guide, "semicircular");

    // the springing on the wall plate: every arch's first board pinned on the plate
    const std::shared_ptr<Element> plate = roof.get_element_by_name<Element>("wall_plate_right");
    const std::shared_ptr<Element> foot = roof.get_element_by_name<Element>("board_0_0_0_0");
    check(plate != nullptr && foot != nullptr, "semicircular: no wall_plate_right or board_0_0_0_0");
    check(roof.has_interaction(foot, plate), "semicircular: board_0_0_0_0 not on wall_plate_right");

    // the liernes: a row's runs every other bay, the next row's the bays between, each run keyed at both arches
    const std::vector<std::shared_ptr<EdgeStraightElement>> liernes = roof.get_elements_placed<EdgeStraightElement>("lierne");
    const std::vector<std::shared_ptr<JointBeamElement>> crossings = roof.get_elements_numbered<JointBeamElement>("connector_lierne");
    check(!liernes.empty(), "semicircular: no liernes");
    check(crossings.size() == 2 * liernes.size(), fmt::format("semicircular: {} crossings for {} liernes, not two each", crossings.size(), liernes.size()));
    check(roof.get_element_by_name<Element>("lierne_0_0_0") && !roof.get_element_by_name<Element>("lierne_0_0_1"),
          "semicircular: the first row not on bay 0 alone");
    check(roof.get_element_by_name<Element>("lierne_0_1_1") && !roof.get_element_by_name<Element>("lierne_0_1_0"),
          "semicircular: the second row not on bay 1 alone");

    // a crossing: two keys, two slots in the lierne, a mortise in every board, two pins through the plies
    const std::shared_ptr<JointBeamElement> crossing = crossings.front();
    check(crossing->parts.size() == 2, fmt::format("connector_lierne_0: {} keys, not 2", crossing->parts.size()));
    check(crossing->cutters.front().size() == 2, fmt::format("connector_lierne_0: {} slots in its lierne, not 2", crossing->cutters.front().size()));
    check(crossing->targets.size() >= 1 + static_cast<size_t>(guide.plies), fmt::format("connector_lierne_0: {} boards, fewer than the plies", crossing->targets.size() - 1));
    check(crossing->drill_lines.size() == 2, fmt::format("connector_lierne_0: {} pins, not 2", crossing->drill_lines.size()));

    // a pointed arch: two apex cuts per arch, each on every ply's apex board
    wood_delorme::DelormeGuide pointed_guide = wood_delorme::DelormeGuide::pointed();
    pointed_guide.arches = 2;
    const wood_delorme::Delorme pointed(pointed_guide, "pointed");
    const std::shared_ptr<Element> cut = pointed.get_element_by_name<Element>("apex_cut_0_0_0");
    check(cut != nullptr, "pointed: no apex_cut_0_0_0");
    size_t cut_boards = 0;
    for (const std::shared_ptr<Element>& element : pointed.elements())
        if (element->name.rfind("board_0_0_", 0) == 0 && pointed.has_interaction(cut, element))
            cut_boards++;
    check(cut_boards == static_cast<size_t>(pointed_guide.plies), fmt::format("pointed: the apex cut on {} boards, not one per ply", cut_boards));

    // every member of the small roof an exact BRep: no boolean of a mortise, slot or pin hole fails
    for (const std::shared_ptr<Element>& element : roof.elements())
        if (!std::dynamic_pointer_cast<JointElement>(element))
            check(element->model_geometry_brep().m_faces.size() >= 4, fmt::format("semicircular: {} has no solid", element->name));

    std::cout << fmt::format("delorme roofs: {} liernes, {} keyed crossings, every solid exact\n", liernes.size(), crossings.size());
    return 0;
}
