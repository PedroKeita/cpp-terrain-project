/**
 * @file MaterialWorld.h
 * @brief Falling-material sandbox on a heightfield: sand, water and lava that slide,
 *        flow and react on top of the terrain rock.
 *
 * Every cell stores a stack of layers, bottom to top: rock, sand, lava, water.
 * Heights are in the same units as the generated heightmap; one cell is one
 * unit wide. The map edges are closed walls: nothing leaves the map.
 *
 * - Sand slides downhill until no slope is steeper than its repose angle.
 * - Water and lava move with the virtual-pipe model (flux between neighbours
 *   driven by the surface height difference), which conserves volume exactly.
 * - Thin water films soak away, so spilled water does not cover the map invisibly.
 * - Lava is far more viscous than water, slowly cools into rock, and turns
 *   into rock (releasing steam) where it meets water.
 */

#ifndef MATERIALWORLD_H
#define MATERIALWORLD_H

#include <Eigen/Core>

namespace terrain {

enum class Material { Rock, Sand, Water, Lava };

struct MaterialParams {
    float sandRepose = 0.8f;      ///< Steepest stable sand slope (height per cell)
    float sandRate = 0.5f;        ///< Fraction of the excess slope removed per substep
    float waterFlow = 40.0f;      ///< Pipe conductance: gravity * pipe area / length
    float waterDamping = 1.2f;    ///< Fraction of flux lost per second (lets the water settle)
    float filmDepth = 0.01f;      ///< Water thinner than this soaks into the ground...
    float filmSoak = 0.01f;       ///< ...at this many height units per second (0 = off)
    float lavaFlow = 15.0f;
    float lavaDamping = 2.5f;     ///< Higher than water: lava is viscous
    float lavaCooling = 0.25f;    ///< Lava height per second that crusts into rock (thin flows freeze first)
    float quenchRate = 3.0f;      ///< Lava height per second turned to rock by water
    float maxSubstep = 1.0f / 60.0f;
};

class MaterialWorld {
public:
    using Grid = Eigen::ArrayXXf;

    explicit MaterialWorld(const Eigen::MatrixXd& rock, const MaterialParams& params = {});

    int rows() const { return static_cast<int>(m_rock.rows()); }
    int cols() const { return static_cast<int>(m_rock.cols()); }
    const MaterialParams& params() const { return m_params; }

    const Grid& layer(Material m) const;
    /// Top of the whole stack at a cell (what you would stand on, or swim at).
    float surface(int row, int col) const;
    /// Total volume of one material on the map.
    float totalMass(Material m) const;
    /// Water turned into steam by lava since the start.
    float steamReleased() const { return m_steam; }

    /**
     * @brief Brush: adds (amount > 0) or removes (amount < 0) material with a smooth falloff.
     * Removing never leaves a negative layer. Rock can be added or removed too.
     */
    void add(Material m, double row, double col, double radius, float amount);

    /// Replaces the rock layer (same size), keeping sand, water and lava. Throws on size mismatch.
    void setRock(const Eigen::MatrixXd& rock);
    /// Removes all sand, water and lava (and their motion).
    void clearMaterials();

    /// Advances the simulation by dt seconds (split into stable substeps). Throws if dt <= 0.
    void step(float dt);

    /// Combined surface (rock + sand + lava + water) as a heightmap.
    Eigen::MatrixXd surfaceHeights() const;

private:
    /// Outgoing flux of one fluid towards the 4 neighbours.
    struct Flux {
        Grid left, right, up, down;
        void resize(int rows, int cols);
    };

    Grid& mutableLayer(Material m);
    void substep(float dt);
    void slideSand();
    void flowFluid(Grid& depth, const Grid& base, Flux& flux, float conductance, float damping, float dt);
    void coolLava(float dt);

    MaterialParams m_params;
    Grid m_rock, m_sand, m_water, m_lava;
    Flux m_waterFlux, m_lavaFlux;
    Grid m_scratch;  ///< Reused buffer (sand transfers)
    float m_steam = 0.0f;
};

} // namespace terrain

#endif // MATERIALWORLD_H
