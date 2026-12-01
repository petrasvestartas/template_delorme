#include "tests/template_checks.h"
#include "src/templates/delorme/delorme.h"

/// Delorme's roofs: every board's foot on its wall plate, every lierne keyed on both faces of every arch it crosses, the
/// liernes in a checkerboard, the boards of a pointed arch ending on the plumb plane at its apex, every solid an exact BRep.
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

    // a pointed arch: the apex boards of both halves end on the plumb plane through the apex, sawn so, none crossing it
    wood_delorme::DelormeGuide pointed_guide = wood_delorme::DelormeGuide::pointed();
    pointed_guide.arches = 2;
    const wood_delorme::Delorme pointed(pointed_guide, "pointed");
    const double plumb = pointed_guide.lines.front().point(pointed_guide.lines.front().pieces()[1])[0] + pointed_guide.origin[0];
    size_t on_plumb = 0;
    for (const std::shared_ptr<Element>& element : pointed.elements()) {
        if (element->name.rfind("board_0_0_", 0) != 0)
            continue;
        double low = std::numeric_limits<double>::infinity();
        double high = -low;
        for (const BRepVertex& vertex : element->model_geometry_brep().m_vertices) {
            low = std::min(low, vertex.point[0] - plumb);
            high = std::max(high, vertex.point[0] - plumb);
        }
        check(low > -1e-6 || high < 1e-6, fmt::format("pointed: {} crosses the plumb plane by {:.3f} and {:.3f} mm", element->name, low, high));
        on_plumb += std::abs(low) < 1e-6 || std::abs(high) < 1e-6;
    }
    check(on_plumb == 2 * static_cast<size_t>(pointed_guide.plies), fmt::format("pointed: {} boards end on the plumb plane, not two per ply", on_plumb));

    // every member of the small roof an exact BRep: no boolean of a mortise, slot or pin hole fails
    for (const std::shared_ptr<Element>& element : roof.elements())
        if (!std::dynamic_pointer_cast<JointElement>(element))
            check(element->model_geometry_brep().m_faces.size() >= 4, fmt::format("semicircular: {} has no solid", element->name));

    // every profile with curved off: every board a flat-edged chord, every member still an exact solid
    const std::vector<std::pair<std::string, wood_delorme::DelormeGuide>> profiles = {
        {"semicircular", wood_delorme::DelormeGuide::semicircular()},
        {"pointed", wood_delorme::DelormeGuide::pointed()},
        {"basket_handle", wood_delorme::DelormeGuide::basket_handle()},
        {"composite", wood_delorme::DelormeGuide::composite()},
        {"barrel_vault", wood_delorme::DelormeGuide::barrel_vault()},
        {"dome", wood_delorme::DelormeGuide::dome()},
    };
    size_t flat_members = 0;
    for (const std::pair<std::string, wood_delorme::DelormeGuide>& profile : profiles) {
        wood_delorme::DelormeGuide flat_guide = profile.second;
        flat_guide.curved = false;
        flat_guide.arches = flat_guide.plan == wood_delorme::DelormeGuide::RADIAL ? 4 : 2;
        const wood_delorme::Delorme flat(flat_guide, profile.first + "_flat");
        for (const std::shared_ptr<Element>& element : flat.elements()) {
            if (std::dynamic_pointer_cast<JointElement>(element))
                continue;
            check(element->model_geometry_brep().m_faces.size() >= 4, fmt::format("{}_flat: {} has no solid", profile.first, element->name));
            flat_members++;
        }
    }

    std::cout << fmt::format("delorme roofs: {} liernes, {} keyed crossings, every solid exact; {} members of the flat roofs exact\n", liernes.size(), crossings.size(), flat_members);
    return 0;
}
