#pragma once
#include "wood_session.h"

using namespace laika_cpp;
using namespace wood_session;

namespace wood_delorme {

// ═══════════════════════════════════════════════════════════════════════════
// ArchArc
// ═══════════════════════════════════════════════════════════════════════════

/// One circular arc of an arch's middle line in its plane, u across and z up, from angle start to end anticlockwise.
struct ArchArc {
    double centre_u = 0.0; // The arc's centre across.
    double centre_z = 0.0; // The arc's centre up.
    double radius = 0.0; // The arc's radius in mm.
    double start = 0.0; // The angle the arc starts at, radians from +u.
    double end = 0.0; // The angle the arc ends at, greater than start.

    /// The arc's length in mm.
    double length() const;
};

// ═══════════════════════════════════════════════════════════════════════════
// ArchLine
// ═══════════════════════════════════════════════════════════════════════════

/// An arch's middle line: its arcs from the right springing over the crown to the left one, in one piece or two pointed halves.
struct ArchLine {
    std::vector<ArchArc> arcs; // The arcs in order, each starting where the one before ends.
    std::vector<size_t> breaks; // Arcs a new board must start at: the pointed apex, where no board may cross.

    /// The point at arc length s from the right springing, in the arch's plane (u, 0, z).
    Point point(double s) const;

    /// The unit tangent at arc length s towards the left springing.
    Vector tangent(double s) const;

    /// The unit radial at arc length s, out of the arch.
    Vector radial(double s) const;

    /// The middle line's length in mm.
    double length() const;

    /// The arc lengths where boards must break: 0, every break, the length.
    std::vector<double> pieces() const;

    /// The middle line from s0 to s1 as rational quadratic arcs, exact, run on before s0 and past s1 along its own arcs by run,
    /// or the concentric line offset out of the arch by offset over the same angles; with plumb, an end that runs on stops
    /// instead where its own arc meets the plumb plane at u = plumb, so a board ends on it exactly, with no cut after.
    NurbsCurve curve(
        double s0, double s1, const std::array<double, 2>& run = {0.0, 0.0}, double offset = 0.0, std::optional<double> plumb = std::nullopt
    ) const;

    /// A semicircle (plein cintre) of span.
    static ArchLine semicircle(double span);

    /// A pointed arch (tiers-point) of span, two arcs of radius from centres on the springing line, meeting at the apex.
    static ArchLine pointed(double span, double radius);

    /// A three-centred basket-handle (anse de panier) of span and rise, the side arcs turning angle degrees.
    static ArchLine basket_handle(double span, double rise, double angle = 60.0);

    /// A quarter circle of radius from the springing at u = radius up to u = top across, a dome's meridian.
    static ArchLine meridian(double radius, double top);
};

// ═══════════════════════════════════════════════════════════════════════════
// DelormeGuide
// ═══════════════════════════════════════════════════════════════════════════

/// The inputs of a Delorme roof (Nouvelles inventions pour bien bastir, 1561) in mm, by default his ordinary roof: arches 2 pieds
/// apart of two plies of boards 4 pieds x 8 pouces x 1 pouce, joints half a board apart, liernes 4 x 1 pouce through a mortise
/// every 2 pieds along the arch, a key 2 1/2 x 1 pouce on each face of every arch, all on a wall plate along each springing.
struct DelormeGuide {
    static constexpr int PARALLEL = 0; // Arches side by side along y: a barrel roof.
    static constexpr int RADIAL = 1; // Meridian arches around z up to an open crown: a dome.

    std::vector<ArchLine> lines = {ArchLine::semicircle(6000.0)}; // The middle line of every arch, a composite roof has two.
    Point origin = Point(0.0, 0.0, 0.0); // Where the roof stands: the middle of its plan on the springing line.
    int plan = PARALLEL; // How the arches stand.
    int arches = 9; // The arches, or the meridians of a dome (even, for the liernes' checkerboard).
    double spacing = 650.0; // Between two arches' middle planes, 2 pieds; a dome's at its springing.
    bool curved = true; // Boards sawn to the arch's curve; false: every board flat-edged, a straight chord, on any profile.
    int plies = 2; // Boards side by side in every arch, their joints staggered.
    double board_length = 1299.0; // A board along the arch, 4 pieds.
    double board_depth = 217.0; // A board across the arch, 8 pouces.
    double board_thickness = 27.0; // A board through the arch, 1 pouce.
    double ply_gap = 0.0; // Between two plies; a lierne passes every board_length / plies along the arch, at every joint.
    int lierne_bays = 1; // The bays a lierne crosses; next row along the arch takes the bays between.
    std::array<double, 2> lierne_section = {108.0, 27.0}; // A lierne along the arch and through its depth, 4 x 1 pouce.
    double lierne_overhang = 40.0; // Beyond the last key at each end of a lierne.
    std::array<double, 3> key = {217.0, 68.0, 27.0}; // A key along the arch's depth, along the arch and along the lierne.
    double pin_radius = 7.0; // The pegs through the plies beside every lierne, a fingertip.
    std::array<double, 2> plate_section = {325.0, 244.0}; // The wall plate across and up, 1 pied x 9 pouces.
    double plate_overhang = 300.0; // The wall plate beyond the last arches.

    /// Delorme's ordinary roof: a semicircle of 6 m on nine arches of two plies of curved boards.
    static DelormeGuide semicircular();

    /// A pointed roof of 6 m, his tiers-point with arcs of three quarters of the span, three plies.
    static DelormeGuide pointed();

    /// A basket-handle ceiling of 6 m rising 2 m, after the hall at Limours.
    static DelormeGuide basket_handle();

    /// The composite section: a semicircle inside a pointed roof on the same wall plate, the attic floor between.
    static DelormeGuide composite();

    /// A barrel vault: the semicircle of 6 m as a long barrel of three plies, its arches close, the liernes crossing one bay each.
    static DelormeGuide barrel_vault();

    /// A dome of 8 m on sixteen meridians up to an open crown of 1.2 m.
    static DelormeGuide dome();
};

}
