#pragma once
#include "src/templates/delorme/delorme_guide.h"

using namespace laika_cpp;
using namespace wood_session;

namespace wood_delorme {

// ═══════════════════════════════════════════════════════════════════════════
// Lierne
// ═══════════════════════════════════════════════════════════════════════════

/// A lierne and where it runs: its arch line, its station along the arch and the arches it crosses.
struct Lierne {
    std::shared_ptr<EdgeStraightElement> lierne; // lierne_<line>_<row>_<first>.
    size_t line = 0; // The arch line it crosses, the outer one first in a composite roof.
    double station = 0.0; // Arc length from the right springing.
    std::vector<size_t> arches; // The arches it crosses, in order.
};

/// Where a lierne crosses an arch in the arch's plane: its point, and the arch's tangent and radial there.
struct Station {
    Point point; // On the arch's middle line, or on its boards' chords.
    Vector tangent; // Along the arch towards its left springing.
    Vector radial; // Out of the arch.
};

// ═══════════════════════════════════════════════════════════════════════════
// Delorme
// ═══════════════════════════════════════════════════════════════════════════

/// A Delorme roof (Nouvelles inventions pour bien bastir, 1561), a session built from its guide: arches of plies of short boards
/// with staggered joints, each board's foot pinned on a straight wall plate, straight liernes in a checkerboard through a
/// mortise in every board they cross, each crossing keyed on both faces of the arch with two pins through its plies.
class Delorme : public WoodSession {
public:
    const DelormeGuide guide; // The geometry the roof is built from; every element is in the session.

    /// The roof of the guide as the session named name.
    explicit Delorme(const DelormeGuide& guide = DelormeGuide(), const std::string& name = "delorme");

    /// Not copied, as a session is not.
    Delorme(const Delorme&) = delete;

    /// Not assigned, as it is not copied.
    Delorme& operator=(const Delorme&) = delete;

private:
    /// Adds every arch's boards under line_<l> > arch_<l>_<j>, and the two cuts of the apex of a pointed arch.
    void add_arches();

    /// Adds the wall plates, straight along each springing or a ring of straight plates under a dome, and pins every foot on one.
    void add_plates();

    /// Adds the liernes row by row along every arch line, each crossing lierne_bays bays, the next row the bays between.
    std::vector<Lierne> add_liernes();

    /// Adds the keyed crossing of every lierne and arch it crosses: the mortise in the boards, the keys and the pins.
    void add_crossings(const std::vector<Lierne>& liernes);

    /// Every ply's boards along the line as arc-length ranges, each half of a pointed arch from its springing to the apex.
    std::vector<std::vector<std::array<double, 2>>> board_ranges(const ArchLine& line) const;

    /// The stations along the line a lierne passes, one at every joint of a ply, each half from its springing.
    std::vector<double> stations(const ArchLine& line) const;

    /// The move from the arch's plane, (u, 0, z) at its middle, to arch j's ply at offset along its normal.
    Xform place(size_t arch, double offset) const;

    /// Where a lierne crosses line l at arc length s in the arch's plane: the line's own frame for curved boards, the average
    /// of the plies' chords for straight ones.
    Station station(size_t l, double s) const;

    /// The arch's thickness across its plies.
    double thickness() const;
};

}
