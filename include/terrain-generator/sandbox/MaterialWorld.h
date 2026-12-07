/**
 * @file MaterialWorld.h
 * @brief Material sandbox on a heightfield: powders, fluids, heat and reactions
 *        on top of the terrain rock.
 *
 * Every cell stores a stack of height layers, bottom to top:
 *   rock, glass, ice (solids) | sand, ash (powders) | lava, water (fluids).
 * It also holds fields that add no height: vegetation cover (0..1), fire
 * intensity (0..1), steam (an amount drifting over the ground) and temperature.
 * Heights use the heightmap's units; one cell is one unit wide. The map edges
 * are closed walls.
 *
 * - Powders slide downhill until no slope is steeper than their repose angle.
 * - Fluids move with the virtual-pipe model, which conserves volume exactly.
 * - Heat spreads between neighbours and relaxes to the ambient temperature.
 *   Lava and fire are heat sources.
 * - Reactions: lava crusts into rock; lava quenched by water turns into volcanic
 *   glass and steam, and enough steam at once blows a crater (debris lands as ash);
 *   hot sand vitrifies into glass; ice melts and water freezes around 0 degrees;
 *   water boils above 100; hot vegetation catches fire, burns into ash and
 *   spreads the fire; water puts fires out.
 * - Wind blows heat and steam downwind, so fires run with it.
 * - Plants grow back on burned land, faster where the ground is moist (near
 *   water) or fertilised by ash; roots at the forest edge crack bare rock
 *   walls into sand.
 */

#ifndef MATERIALWORLD_H
#define MATERIALWORLD_H

#include <Eigen/Core>

namespace terrain {

enum class Material {
    Rock, Sand, Water, Lava,   // original four
    Ice, Glass, Ash,           // new height layers
    Vegetation, Fire, Steam,   // fields: no height
};

struct MaterialParams {
    // Powders
    float sandRepose = 0.8f;      ///< Steepest stable sand slope (height per cell)
    float ashRepose = 0.6f;       ///< Ash is finer: flatter piles
    float sandRate = 0.5f;        ///< Fraction of the excess slope removed per substep

    // Fluids
    float waterFlow = 40.0f;      ///< Pipe conductance: gravity * pipe area / length
    float waterDamping = 1.2f;    ///< Fraction of flux lost per second (lets the water settle)
    float filmDepth = 0.01f;      ///< Water thinner than this soaks into the ground...
    float filmSoak = 0.01f;       ///< ...at this many height units per second (0 = off)
    float lavaFlow = 15.0f;
    float lavaDamping = 2.5f;     ///< Higher than water: lava is viscous
    float lavaYield = 0.25f;      ///< Lava thinner than this stops flowing (forms thick lobes)
    float lavaCooling = 0.25f;    ///< Lava height per second that crusts into rock (thin flows freeze first)
    float quenchRate = 3.0f;      ///< Lava height per second turned to glass by water

    // Heat (degrees Celsius)
    float ambientTemperature = 15.0f;
    float lavaTemperature = 1100.0f;
    float fireTemperature = 650.0f;
    float heatDiffusion = 3.0f;   ///< Cells^2 per second
    float heatLoss = 0.25f;       ///< Per second, towards ambient: keeps heat local

    // Phase changes
    float sandMeltTemperature = 900.0f;
    float sandMeltRate = 0.5f;    ///< Height per second turned to glass when hot enough
    float iceMeltRate = 0.002f;   ///< Height per second per degree above zero
    float freezeRate = 0.004f;    ///< Height per second per degree below zero
    float boilRate = 0.004f;      ///< Height per second per degree above 100

    // Explosions (steam from quenching builds pressure)
    float explosionPressure = 0.6f;   ///< Steam in one cell (recent) that triggers a blast
    float pressureRelease = 3.0f;     ///< Per second: slow quenching never builds up
    float explosionRadius = 5.0f;     ///< Cells
    float explosionDepth = 1.5f;      ///< Height dug at the centre

    // Vegetation and fire
    float vegetationMinHeight = 0.5f; ///< Above the sea...
    float vegetationMaxHeight = 60.0f;///< ...below the bare rock of high mountains
    float vegetationMaxSlope = 1.5f;  ///< Height per cell
    float seaLevel = 0.0f;
    float igniteTemperature = 300.0f;
    float flammabilitySpread = 0.6f;  ///< Per-cell variation of the ignition point (patchy, ragged fronts)
    float burnRate = 0.4f;            ///< Vegetation burned per second
    float ashPerVegetation = 0.4f;    ///< Ash height left by fully burned cover
    float fireDecay = 1.0f;           ///< Per second once there is nothing left to burn

    // Wind, regrowth and roots
    float windHeat = 1.0f;            ///< How strongly wind carries heat (1 = moves with the air)
    float regrowRate = 0.005f;        ///< Plant cover per second on dry land
    float regrowWetRate = 0.08f;      ///< Extra per second on fully moist land
    float ashFertility = 1.0f;        ///< Extra growth factor where ash lies
    float moistureSpread = 4.0f;      ///< Cells^2 per second: moisture reach around water
    float moistureFade = 0.3f;        ///< Per second
    float rootWeathering = 0.02f;     ///< Rock height per second cracked into sand by roots

    // Steam
    float steamDecay = 0.5f;          ///< Per second
    float steamDiffusion = 2.0f;      ///< Cells^2 per second

    float maxSubstep = 1.0f / 60.0f;
};

class MaterialWorld {
public:
    using Grid = Eigen::ArrayXXf;

    /// Vegetation starts on low, gentle land above params.seaLevel.
    explicit MaterialWorld(const Eigen::MatrixXd& rock, const MaterialParams& params = {});

    int rows() const { return static_cast<int>(m_rock.rows()); }
    int cols() const { return static_cast<int>(m_rock.cols()); }
    const MaterialParams& params() const { return m_params; }

    const Grid& layer(Material m) const;
    const Grid& temperature() const { return m_temperature; }
    /// Wind in cells per second: x() along columns, y() along rows.
    const Eigen::Vector2f& wind() const { return m_wind; }
    void setWind(const Eigen::Vector2f& wind) { m_wind = wind; }
    /// Top of the whole stack at a cell (what you would stand on, or swim at).
    float surface(int row, int col) const;
    /// Total amount of one material on the map.
    float totalMass(Material m) const;
    /// Water turned into steam by heat since the start.
    float steamReleased() const { return m_steamReleased; }
    /// Number of steam explosions since the start.
    int explosions() const { return m_explosions; }

    /**
     * @brief Brush: adds (amount > 0) or removes (amount < 0) material with a smooth falloff.
     * Layers never go negative (rock excepted); vegetation and fire stay within 0..1.
     */
    void add(Material m, double row, double col, double radius, float amount);

    /// Replaces the rock layer (same size), keeping everything else. Throws on size mismatch.
    void setRock(const Eigen::MatrixXd& rock);
    /// Removes every added material, fire and steam, and resets the temperature.
    void clearMaterials();

    /// Advances the simulation by dt seconds (split into stable substeps). Throws if dt <= 0.
    void step(float dt);

    /// Combined surface (all height layers) as a heightmap.
    Eigen::MatrixXd surfaceHeights() const;

private:
    /// Outgoing flux of one fluid towards the 4 neighbours.
    struct Flux {
        Grid left, right, up, down;
        void resize(int rows, int cols);
    };

    Grid& mutableLayer(Material m);
    Grid solids() const { return m_rock + m_glass + m_ice; }
    void substep(float dt);
    void slidePowder(Grid& powder, const Grid& below, float repose);
    void flowFluid(Grid& depth, const Grid& base, Flux& flux, float conductance, float damping, float dt,
                   float yield = 0.0f);

    // MaterialReactions.cpp
    void seedVegetation();
    void updateHeat(float dt);
    void react(float dt);
    void reactCell(int r, int c, float dt);
    void quenchLava(int r, int c, float dt);
    void explode(int row, int col);
    void updateSteam(float dt);
    void diffuse(Grid& field, float rate, float dt);
    void advect(Grid& field, float strength, float dt);  ///< Upwind transport by the wind
    void updateMoisture(float dt);
    void growPlants(float dt);

    MaterialParams m_params;
    Grid m_rock, m_glass, m_ice, m_sand, m_ash, m_lava, m_water;
    Grid m_vegetation, m_fire, m_steam, m_temperature, m_pressure;
    Grid m_ignitionPoint;  ///< Per-cell ignition temperature (fixed noise: dry and damp patches)
    Grid m_fertile;        ///< 1 where plants can live (low, gentle land at the start)
    Grid m_moisture;       ///< 0..1, high near water
    Eigen::Vector2f m_wind = Eigen::Vector2f::Zero();
    Flux m_waterFlux, m_lavaFlux;
    Grid m_scratch;  ///< Reused buffer (powder transfers, diffusion)
    float m_steamReleased = 0.0f;
    int m_explosions = 0;
};

} // namespace terrain

#endif // MATERIALWORLD_H
