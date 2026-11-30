#include "src/templates/delorme/delorme_guide.h"

namespace wood_delorme {

// ═══════════════════════════════════════════════════════════════════════════
// ArchArc
// ═══════════════════════════════════════════════════════════════════════════
double ArchArc::length() const {
    return radius * (end - start);
}

// ═══════════════════════════════════════════════════════════════════════════
// ArchLine
// ═══════════════════════════════════════════════════════════════════════════
namespace {

/// The cosine and sine of angle, exact on the quarter turns so a springing at a half turn lies exactly on the springing line.
std::array<double, 2> turn(double angle) {

    const double quarters = angle / (0.5 * Tolerance::PI);
    if (std::abs(quarters - std::round(quarters)) < 1e-12) {
        const int k = ((static_cast<int>(std::round(quarters)) % 4) + 4) % 4;
        const std::array<std::array<double, 2>, 4> exact = {{{1.0, 0.0}, {0.0, 1.0}, {-1.0, 0.0}, {0.0, -1.0}}};
        return exact[k];
    }
    return {std::cos(angle), std::sin(angle)};
}

/// The arc holding arc length s and the angle there, s clamped to the line.
std::pair<const ArchArc*, double> locate(const std::vector<ArchArc>& arcs, double s) {

    double before = 0.0;
    for (size_t i = 0; i < arcs.size(); i++) {
        const double length = arcs[i].length();
        if (s <= before + length || i + 1 == arcs.size()) {
            const double along = std::clamp(s - before, 0.0, length);
            return {&arcs[i], arcs[i].start + along / arcs[i].radius};
        }
        before += length;
    }
    return {&arcs.front(), arcs.front().start};
}

}

Point ArchLine::point(double s) const {

    const std::pair<const ArchArc*, double> at = locate(arcs, s);
    const ArchArc& arc = *at.first;
    const std::array<double, 2> way = turn(at.second);
    return Point(arc.centre_u + arc.radius * way[0], 0.0, arc.centre_z + arc.radius * way[1]);
}

Vector ArchLine::tangent(double s) const {

    const double angle = locate(arcs, s).second;
    return Vector(-std::sin(angle), 0.0, std::cos(angle));
}

Vector ArchLine::radial(double s) const {

    const double angle = locate(arcs, s).second;
    return Vector(std::cos(angle), 0.0, std::sin(angle));
}

double ArchLine::length() const {

    double total = 0.0;
    for (const ArchArc& arc : arcs)
        total += arc.length();
    return total;
}

std::vector<double> ArchLine::pieces() const {

    std::vector<double> stations = {0.0};
    double before = 0.0;
    for (size_t i = 0; i < arcs.size(); i++) {
        if (std::find(breaks.begin(), breaks.end(), i) != breaks.end() && i > 0)
            stations.push_back(before);
        before += arcs[i].length();
    }
    stations.push_back(before);
    return stations;
}

NurbsCurve ArchLine::curve(double s0, double s1, const std::array<double, 2>& run, double offset, std::optional<double> plumb) const {

    // the part of every arc between s0 and s1, the first run back and the last run on by run
    std::vector<std::array<double, 2>> angles;
    std::vector<const ArchArc*> pieces;
    double before = 0.0;
    for (const ArchArc& arc : arcs) {
        const double from = std::max(s0, before);
        const double to = std::min(s1, before + arc.length());
        if (to - from > 1e-9) {
            angles.push_back({arc.start + (from - before) / arc.radius, arc.start + (to - before) / arc.radius});
            pieces.push_back(&arc);
        }
        before += arc.length();
    }
    angles.front()[0] -= run[0] / pieces.front()->radius;
    angles.back()[1] += run[1] / pieces.back()->radius;

    // an end that runs on stops on the plumb plane instead, where its own arc at this offset meets it
    if (plumb) {
        for (size_t end = 0; end < 2; end++) {
            if (run[end] <= 0.0)
                continue;
            const ArchArc& arc = end == 0 ? *pieces.front() : *pieces.back();
            double& angle = end == 0 ? angles.front()[0] : angles.back()[1];
            const double meets = std::acos(std::clamp((*plumb - arc.centre_u) / (arc.radius + offset), -1.0, 1.0));
            angle = std::abs(meets - angle) <= std::abs(-meets - angle) ? meets : -meets;
        }
    }

    // each part a rational quadratic at the offset radius: its ends, and the corner where their tangents meet weighted by the
    // half angle's cosine
    std::vector<Point> points;
    std::vector<double> weights;
    for (size_t i = 0; i < pieces.size(); i++) {
        const ArchArc& arc = *pieces[i];
        const double radius = arc.radius + offset;
        const double half = 0.5 * (angles[i][1] - angles[i][0]);
        const double middle = 0.5 * (angles[i][0] + angles[i][1]);
        const double corner = radius / std::cos(half);
        if (i == 0) {
            const std::array<double, 2> first = turn(angles[i][0]);
            points.push_back(Point(arc.centre_u + radius * first[0], 0.0, arc.centre_z + radius * first[1]));
            weights.push_back(1.0);
        }
        points.push_back(Point(arc.centre_u + corner * std::cos(middle), 0.0, arc.centre_z + corner * std::sin(middle)));
        weights.push_back(std::cos(half));
        const std::array<double, 2> last = turn(angles[i][1]);
        points.push_back(Point(arc.centre_u + radius * last[0], 0.0, arc.centre_z + radius * last[1]));
        weights.push_back(1.0);
    }

    std::vector<double> knots;
    std::vector<int> mults;
    for (size_t k = 0; k <= pieces.size(); k++) {
        knots.push_back(static_cast<double>(k));
        mults.push_back(k == 0 || k == pieces.size() ? 3 : 2);
    }
    return NurbsCurve::create_from_parameters(points, weights, knots, mults, 2);
}

ArchLine ArchLine::semicircle(double span) {

    ArchLine line;
    line.arcs = {{0.0, 0.0, 0.5 * span, 0.0, Tolerance::PI}};
    return line;
}

ArchLine ArchLine::pointed(double span, double radius) {

    const double half = 0.5 * span;
    const double apex = std::acos((radius - half) / radius);

    ArchLine line;
    line.arcs = {
        {half - radius, 0.0, radius, 0.0, apex},
        {radius - half, 0.0, radius, Tolerance::PI - apex, Tolerance::PI},
    };
    line.breaks = {1};
    return line;
}

ArchLine ArchLine::basket_handle(double span, double rise, double angle) {

    // the crown arc's radius from the span, the rise and the side arcs' turn; the side arcs' from the crown arc
    const double half = 0.5 * span;
    const double turn = angle * Tolerance::PI / 180.0;
    const double crown = (half - rise * (1.0 - std::cos(turn)) / std::sin(turn)) /
                         (std::cos(turn) - (1.0 - std::sin(turn)) * (1.0 - std::cos(turn)) / std::sin(turn));
    const double side = (rise - crown * (1.0 - std::sin(turn))) / std::sin(turn);

    ArchLine line;
    line.arcs = {
        {half - side, 0.0, side, 0.0, turn},
        {0.0, rise - crown, crown, turn, Tolerance::PI - turn},
        {side - half, 0.0, side, Tolerance::PI - turn, Tolerance::PI},
    };
    return line;
}

ArchLine ArchLine::meridian(double radius, double top) {

    ArchLine line;
    line.arcs = {{0.0, 0.0, radius, 0.0, std::acos(top / radius)}};
    return line;
}

// ═══════════════════════════════════════════════════════════════════════════
// DelormeGuide
// ═══════════════════════════════════════════════════════════════════════════
DelormeGuide DelormeGuide::semicircular() {
    return DelormeGuide();
}

DelormeGuide DelormeGuide::pointed() {

    DelormeGuide guide;
    guide.lines = {ArchLine::pointed(6000.0, 4500.0)};
    guide.plies = 3;
    return guide;
}

DelormeGuide DelormeGuide::basket_handle() {

    DelormeGuide guide;
    guide.lines = {ArchLine::basket_handle(6000.0, 2000.0)};
    return guide;
}

DelormeGuide DelormeGuide::composite() {

    // the semicircle's feet beside the pointed roof's on one wide wall plate
    DelormeGuide guide;
    guide.lines = {ArchLine::pointed(6000.0, 6000.0), ArchLine::semicircle(6000.0 - 2.0 * (guide.board_depth + 20.0))};
    guide.plate_section = {2.0 * guide.board_depth + 120.0, 244.0};
    return guide;
}

DelormeGuide DelormeGuide::straight_boards() {

    DelormeGuide guide;
    guide.lines = {ArchLine::pointed(6000.0, 4500.0)};
    guide.curved = false;
    guide.plies = 3;
    guide.board_length = 975.0;
    return guide;
}

DelormeGuide DelormeGuide::dome() {

    DelormeGuide guide;
    guide.lines = {ArchLine::meridian(4000.0, 600.0)};
    guide.plan = RADIAL;
    guide.arches = 16;
    return guide;
}

}
