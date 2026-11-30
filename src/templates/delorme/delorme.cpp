#include "src/templates/delorme/delorme.h"

namespace wood_delorme {

// ═══════════════════════════════════════════════════════════════════════════
// Constructor
// ═══════════════════════════════════════════════════════════════════════════
Delorme::Delorme(const DelormeGuide& guide, const std::string& name)
    : WoodSession(name),
      guide(guide) {

    // arches: every arch's plies of boards, their joints staggered, the apex of a pointed arch cut plumb
    add_arches();

    // wall plates: straight along each springing, or a ring of straight plates under a dome, every foot pinned on one
    add_plates();

    // liernes: straight, row by row along the arches, each over lierne_bays bays, the next row over the bays between
    const std::vector<Lierne> liernes = add_liernes();

    // crossings: every lierne keyed on both faces of every arch it crosses, two pins through the plies beside it
    add_crossings(liernes);
}

// ═══════════════════════════════════════════════════════════════════════════
// Arches
// ═══════════════════════════════════════════════════════════════════════════
void Delorme::add_arches() {

    const double depth = guide.board_depth;
    const double half = 0.5 * guide.board_thickness;

    for (size_t l = 0; l < guide.lines.size(); l++) {
        const ArchLine& line = guide.lines[l];
        const std::vector<std::vector<std::array<double, 2>>> ranges = board_ranges(line);
        const std::vector<double> pieces = line.pieces();
        const double apex = pieces.size() > 2 ? pieces[1] : -1.0;
        // a curved board at the apex ends on the plumb plane through it, sawn so, not cut after
        const std::optional<double> plumb = apex >= 0.0 ? std::optional<double>(line.point(apex)[0]) : std::nullopt;
        const std::shared_ptr<TreeNode> line_group = group_named(fmt::format("line_{}", l));

        for (size_t j = 0; j < static_cast<size_t>(guide.arches); j++) {
            const std::shared_ptr<TreeNode> arch_group = group_named(fmt::format("arch_{}_{}", l, j), line_group);
            std::array<std::vector<std::shared_ptr<Element>>, 2> apex_boards;

            for (size_t p = 0; p < ranges.size(); p++) {
                const double offset = (static_cast<double>(p) - 0.5 * (guide.plies - 1)) * (guide.board_thickness + guide.ply_gap);
                const Xform move = place(j, offset);

                for (size_t b = 0; b < ranges[p].size(); b++) {
                    const double s0 = ranges[p][b][0];
                    const double s1 = ranges[p][b][1];
                    const std::array<bool, 2> at_apex = {std::abs(s0 - apex) < 1e-6, std::abs(s1 - apex) < 1e-6};
                    const std::array<double, 2> run = {at_apex[0] ? depth : 0.0, at_apex[1] ? depth : 0.0};
                    const std::string name = fmt::format("board_{}_{}_{}_{}", l, j, p, b);

                    // the board: sawn to the arch's curve, a plate between its outer and inner arcs on both faces, or a
                    // straight chord, its ends square to the arch
                    std::shared_ptr<Element> board;
                    if (guide.curved) {
                        const Xform front = move * Xform::translation(0.0, -half, 0.0);
                        const Xform back = move * Xform::translation(0.0, half, 0.0);
                        board = std::make_shared<FaceCurvedElement>(
                            line.curve(s0, s1, run, 0.5 * depth, plumb).transformed(front),
                            line.curve(s0, s1, run, 0.5 * depth, plumb).transformed(back),
                            line.curve(s0, s1, run, -0.5 * depth, plumb).transformed(front),
                            line.curve(s0, s1, run, -0.5 * depth, plumb).transformed(back),
                            name
                        );
                    } else {
                        const Point start = line.point(s0);
                        const Point end = line.point(s1);
                        const Vector chord = (end - start).normalized();
                        const Point first = start - chord * run[0];
                        const Point last = end + chord * run[1];
                        const Vector out_first = line.radial(s0) * (0.5 * depth);
                        const Vector out_last = line.radial(s1) * (0.5 * depth);
                        const Polyline outline = Polyline({first - out_first, last - out_last, last + out_last, first + out_first}).closed();
                        board = std::make_shared<FacePlanarElement>(
                            outline.transformed(Xform::translation(0.0, -half, 0.0)).transformed(move),
                            outline.transformed(Xform::translation(0.0, half, 0.0)).transformed(move),
                            name
                        );
                    }
                    add(board, arch_group);

                    if (at_apex[1] && !guide.curved)
                        apex_boards[0].push_back(board);
                    if (at_apex[0] && !guide.curved)
                        apex_boards[1].push_back(board);
                }
            }

            // the apex: each half's straight boards run past it and are cut plumb on it, the right half keeping +u, the left -u;
            // curved boards already end on it
            if (apex < 0.0 || guide.curved)
                continue;
            const Point top = line.point(apex);
            const std::array<Plane, 2> planes = {
                Plane(top, Vector(0.0, 1.0, 0.0), Vector(0.0, 0.0, 1.0)),
                Plane(top, Vector(0.0, 0.0, 1.0), Vector(0.0, 1.0, 0.0)),
            };
            for (size_t side = 0; side < 2; side++) {
                const std::shared_ptr<JointCutPlaneElement> cut = std::make_shared<JointCutPlaneElement>(
                    planes[side].transformed(place(j, 0.0)), 2.0 * depth, fmt::format("apex_cut_{}_{}_{}", l, j, side)
                );
                add(cut, arch_group);
                for (const std::shared_ptr<Element>& board : apex_boards[side])
                    add_interaction(cut, board, cut->interaction(0));
            }
        }
    }
}

// ═══════════════════════════════════════════════════════════════════════════
// Wall plates
// ═══════════════════════════════════════════════════════════════════════════
void Delorme::add_plates() {

    const std::shared_ptr<TreeNode> plates_group = group_named("wall_plates");
    const std::shared_ptr<TreeNode> connectors = group_named("connectors");
    const double width = guide.plate_section[0];
    const double height = guide.plate_section[1];

    // a straight plate along local y from y0 to y1 under u, its top on the springing line
    const auto plate = [&](double u, double y0, double y1, const Xform& move, const std::string& name) {
        const Polyline section = Polyline({
            Point(u - 0.5 * width, y0, -height), Point(u + 0.5 * width, y0, -height),
            Point(u + 0.5 * width, y0, 0.0), Point(u - 0.5 * width, y0, 0.0),
        }).closed();
        const Line axis = Line::from_points(Point(u, y0, -0.5 * height), Point(u, y1, -0.5 * height));
        const std::shared_ptr<EdgeStraightElement> member =
            EdgeStraightElement::from_section(axis.transformed(move), section.transformed(move), name);
        add(member, plates_group);
        return member;
    };

    // every foot's board on the plate under it: their face contact, and a pin up through the plate into it
    size_t pins_made = 0;
    const auto pin_foot = [&](const std::string& board_name, const std::shared_ptr<EdgeStraightElement>& under) {
        const std::shared_ptr<Element> board = get_element_by_name<Element>(board_name);
        const std::shared_ptr<InteractionContactFace> contact = compute_face_contact(board, under);
        if (!contact)
            throw std::runtime_error(fmt::format("Delorme: {} does not stand on {}", board_name, under->name));
        add_interaction(board, under, contact);
        // one pin in the middle of the foot, driven up from under the plate through it and into the board's end, as far from
        // the board's curved edges as it can be, so its hole meets flat faces only and the board's arcs stay exact
        const std::shared_ptr<JointBeamElement> pins =
            JointBeamElement::headed_pins(*under, *board, *contact, PinLayout::horizontal, 1, 0.45 * guide.board_thickness, 0.0, guide.pin_radius, guide.plate_section[1] + 100.0);
        if (!pins)
            throw std::runtime_error(fmt::format("Delorme: no pins fit between {} and {}", board_name, under->name));
        pins->name = fmt::format("connector_foot_{}", pins_made++);
        add(pins, connectors);
        add_interaction(pins, under, pins->interaction(0));
        add_interaction(pins, board, pins->interaction(1));
    };

    const size_t arches = static_cast<size_t>(guide.arches);
    if (guide.plan == DelormeGuide::PARALLEL) {
        const double reach = 0.5 * (arches - 1) * guide.spacing + guide.plate_overhang;
        const Xform move = Xform::translation(guide.origin[0], guide.origin[1], guide.origin[2]);
        for (int side : {1, -1}) {
            double u = 0.0;
            for (const ArchLine& line : guide.lines)
                u += line.point(side > 0 ? 0.0 : line.length())[0];
            u /= static_cast<double>(guide.lines.size());
            const std::shared_ptr<EdgeStraightElement> under = plate(u, -reach, reach, move, side > 0 ? "wall_plate_right" : "wall_plate_left");

            for (size_t l = 0; l < guide.lines.size(); l++) {
                const std::vector<std::vector<std::array<double, 2>>> ranges = board_ranges(guide.lines[l]);
                for (size_t j = 0; j < arches; j++)
                    for (size_t p = 0; p < ranges.size(); p++) {
                        size_t b = 0;
                        for (size_t k = 0; k < ranges[p].size(); k++)
                            if ((side > 0 && ranges[p][k][0] < 1e-6) || (side < 0 && ranges[p][k][1] > guide.lines[l].length() - 1e-6))
                                b = k;
                        pin_foot(fmt::format("board_{}_{}_{}_{}", l, j, p, b), under);
                    }
            }
        }
        return;
    }

    // a dome: a ring of straight plates, each square under one meridian's foot, meeting its neighbours at the corners
    const double radius = guide.lines.front().point(0.0)[0];
    const double reach = (radius + 0.5 * width) * std::tan(Tolerance::PI / arches);
    for (size_t j = 0; j < arches; j++) {
        const std::shared_ptr<EdgeStraightElement> under = plate(radius, -reach, reach, place(j, 0.0), fmt::format("wall_plate_{}", j));
        const std::vector<std::vector<std::array<double, 2>>> ranges = board_ranges(guide.lines.front());
        for (size_t p = 0; p < ranges.size(); p++)
            pin_foot(fmt::format("board_0_{}_{}_0", j, p), under);
    }
}

// ═══════════════════════════════════════════════════════════════════════════
// Liernes
// ═══════════════════════════════════════════════════════════════════════════
std::vector<Lierne> Delorme::add_liernes() {

    const std::shared_ptr<TreeNode> liernes_group = group_named("liernes");
    const size_t arches = static_cast<size_t>(guide.arches);
    const bool dome = guide.plan == DelormeGuide::RADIAL;
    const size_t bays = dome ? 1 : static_cast<size_t>(std::max(guide.lierne_bays, 1));
    const double reach = 0.5 * thickness();
    std::vector<Lierne> liernes;

    for (size_t l = 0; l < guide.lines.size(); l++) {
        const std::vector<double> rows = stations(guide.lines[l]);

        for (size_t k = 0; k < rows.size(); k++) {
            const Station local = station(l, rows[k]);
            const size_t last_bay = dome ? arches : arches - 1;

            // this row's bays: every other run of lierne_bays bays, the next row the runs between
            for (size_t first = 0; first < last_bay; first += bays) {
                if ((first / bays) % 2 != k % 2)
                    continue;

                Lierne lierne;
                lierne.line = l;
                lierne.station = rows[k];
                for (size_t j = first; j <= first + bays && (dome || j < arches); j++)
                    lierne.arches.push_back(dome ? j % arches : j);
                if (lierne.arches.size() < 2)
                    continue;

                // its axis through the arches' stations, out past the keys on the outer faces
                const Point start = local.point.transformed(place(lierne.arches.front(), 0.0));
                const Point end = local.point.transformed(place(lierne.arches.back(), 0.0));
                const Vector axis = (end - start).normalized();
                const Vector normal = Vector(0.0, 1.0, 0.0).transformed(place(lierne.arches.front(), 0.0)).normalized();
                const double out = reach / std::abs(axis.dot(normal)) + guide.key[2] + guide.lierne_overhang;
                const Vector radial = (local.radial.transformed(place(lierne.arches.front(), 0.0)) +
                                       local.radial.transformed(place(lierne.arches.back(), 0.0))).normalized();
                const Vector up = (radial - axis * radial.dot(axis)).normalized();
                const Vector across = up.cross(axis).normalized();

                const Point foot = start - axis * out;
                const Polyline section = Polyline({
                    foot - across * (0.5 * guide.lierne_section[0]) - up * (0.5 * guide.lierne_section[1]),
                    foot + across * (0.5 * guide.lierne_section[0]) - up * (0.5 * guide.lierne_section[1]),
                    foot + across * (0.5 * guide.lierne_section[0]) + up * (0.5 * guide.lierne_section[1]),
                    foot - across * (0.5 * guide.lierne_section[0]) + up * (0.5 * guide.lierne_section[1]),
                }).closed();
                lierne.lierne = EdgeStraightElement::from_section(
                    Line::from_points(foot, end + axis * out), section, fmt::format("lierne_{}_{}_{}", l, k, first)
                );
                add(lierne.lierne, liernes_group);
                liernes.push_back(lierne);
            }
        }
    }
    return liernes;
}

// ═══════════════════════════════════════════════════════════════════════════
// Crossings
// ═══════════════════════════════════════════════════════════════════════════
void Delorme::add_crossings(const std::vector<Lierne>& liernes) {

    const std::shared_ptr<TreeNode> connectors = group_named("connectors");
    size_t crossings = 0;

    for (const Lierne& lierne : liernes) {
        const ArchLine& line = guide.lines[lierne.line];
        const std::vector<std::vector<std::array<double, 2>>> ranges = board_ranges(line);
        const Station local = station(lierne.line, lierne.station);
        const Vector axis = lierne.lierne->chord().to_vector().normalized();

        for (size_t j : lierne.arches) {
            // the boards of every ply the lierne passes: one, or two where it passes a joint
            std::vector<std::shared_ptr<Element>> boards;
            for (size_t p = 0; p < ranges.size(); p++)
                for (size_t b = 0; b < ranges[p].size(); b++)
                    if (ranges[p][b][0] < lierne.station + 0.5 * guide.lierne_section[0] && ranges[p][b][1] > lierne.station - 0.5 * guide.lierne_section[0])
                        boards.push_back(get_element_by_name<Element>(fmt::format("board_{}_{}_{}_{}", lierne.line, j, p, b)));

            std::vector<const Element*> targets;
            for (const std::shared_ptr<Element>& board : boards)
                targets.push_back(board.get());

            const Xform move = place(j, 0.0);
            const Plane arch(local.point.transformed(move), local.tangent.transformed(move), local.radial.transformed(move));
            const std::shared_ptr<JointBeamElement> crossing = JointBeamElement::keyed_lierne(
                *lierne.lierne, targets, arch, axis, thickness(), guide.lierne_section, guide.key, 1.5, guide.pin_radius
            );
            if (!crossing)
                throw std::runtime_error(fmt::format("Delorme: {} runs in the plane of arch {}", lierne.lierne->name, j));

            crossing->name = fmt::format("connector_lierne_{}", crossings++);
            add(crossing, connectors);
            add_interaction(crossing, lierne.lierne, crossing->interaction(0));
            for (size_t i = 0; i < boards.size(); i++)
                add_interaction(crossing, boards[i], crossing->interaction(i + 1));
        }
    }
}

// ═══════════════════════════════════════════════════════════════════════════
// Layout
// ═══════════════════════════════════════════════════════════════════════════
std::vector<std::vector<std::array<double, 2>>> Delorme::board_ranges(const ArchLine& line) const {

    const std::vector<double> pieces = line.pieces();
    std::vector<std::vector<std::array<double, 2>>> ranges(static_cast<size_t>(guide.plies));

    for (size_t i = 0; i + 1 < pieces.size(); i++) {
        // the second half of a pointed arch is laid from its own springing, back up to the apex
        const bool backward = pieces.size() > 2 && i + 2 == pieces.size();
        const double length = pieces[i + 1] - pieces[i];

        for (size_t p = 0; p < ranges.size(); p++) {
            // a ply starts with a part board, the next ply's longer by a share, then whole boards; a short last one joins the one before
            std::vector<double> joints = {0.0};
            double at = guide.board_length * static_cast<double>(p + 1) / guide.plies;
            while (at < length) {
                joints.push_back(at);
                at += guide.board_length;
            }
            if (length - joints.back() < 0.35 * guide.board_length && joints.size() > 1)
                joints.back() = length;
            else
                joints.push_back(length);

            for (size_t b = 0; b + 1 < joints.size(); b++)
                ranges[p].push_back(backward ? std::array<double, 2>{pieces[i + 1] - joints[b + 1], pieces[i + 1] - joints[b]}
                                             : std::array<double, 2>{pieces[i] + joints[b], pieces[i] + joints[b + 1]});
        }
    }

    for (std::vector<std::array<double, 2>>& ply : ranges)
        std::sort(ply.begin(), ply.end());
    return ranges;
}

std::vector<double> Delorme::stations(const ArchLine& line) const {

    const std::vector<double> pieces = line.pieces();
    const double step = guide.board_length / guide.plies;
    std::vector<double> rows;

    for (size_t i = 0; i + 1 < pieces.size(); i++) {
        const bool backward = pieces.size() > 2 && i + 2 == pieces.size();
        const double length = pieces[i + 1] - pieces[i];
        for (double at = step; at < length - 0.5 * step; at += step)
            rows.push_back(backward ? pieces[i + 1] - at : pieces[i] + at);
    }
    std::sort(rows.begin(), rows.end());
    return rows;
}

Xform Delorme::place(size_t arch, double offset) const {

    const Xform origin = Xform::translation(guide.origin[0], guide.origin[1], guide.origin[2]);
    if (guide.plan == DelormeGuide::RADIAL) {
        const double turn = 360.0 * static_cast<double>(arch) / guide.arches;
        return origin * Xform::rotation_z(turn, true) * Xform::translation(0.0, offset, 0.0);
    }
    const double along = (static_cast<double>(arch) - 0.5 * (guide.arches - 1)) * guide.spacing;
    return origin * Xform::translation(0.0, along + offset, 0.0);
}

Station Delorme::station(size_t l, double s) const {

    const ArchLine& line = guide.lines[l];
    if (guide.curved)
        return {line.point(s), line.tangent(s), line.radial(s)};

    // straight boards: the average of every ply's chord at s, its direction the tangent
    const std::vector<std::vector<std::array<double, 2>>> ranges = board_ranges(line);
    Vector point(0.0, 0.0, 0.0);
    Vector tangent(0.0, 0.0, 0.0);
    for (const std::vector<std::array<double, 2>>& ply : ranges)
        for (const std::array<double, 2>& range : ply)
            if (range[0] <= s + 1e-6 && s <= range[1] + 1e-6) {
                const Point start = line.point(range[0]);
                const Point end = line.point(range[1]);
                const double t = (s - range[0]) / (range[1] - range[0]);
                point += Vector(start[0], start[1], start[2]) * (1.0 - t) + Vector(end[0], end[1], end[2]) * t;
                tangent += (end - start).normalized();
                break;
            }
    point *= 1.0 / static_cast<double>(ranges.size());
    tangent = tangent.normalized();
    return {Point(point[0], point[1], point[2]), tangent, Vector(tangent[2], 0.0, -tangent[0])};
}

double Delorme::thickness() const {
    return guide.plies * guide.board_thickness + (guide.plies - 1) * guide.ply_gap;
}

}
