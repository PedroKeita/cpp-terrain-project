/**
 * @file MaterialSimulation.h
 * @brief Runs a MaterialWorld on its own thread at a fixed rate.
 *
 * Callers never touch the world directly: they queue commands (brush strokes,
 * sculpting, a new terrain) and read the latest published snapshot. Commands
 * are applied even while paused, so painting works with the clock stopped.
 */

#ifndef MATERIALSIMULATION_H
#define MATERIALSIMULATION_H

#include "terrain-generator/sandbox/MaterialWorld.h"
#include "terrain-generator/sandbox/Sculpt.h"

#include <Eigen/Core>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace terrain {

class MaterialSimulation {
public:
    /// Everything needed to draw one frame of the world.
    struct Snapshot {
        std::uint64_t frame = 0; ///< Increases with every published change
        Eigen::MatrixXd surface; ///< Rock + sand + lava + water
        MaterialWorld::Grid sand, water, lava, ice, glass, ash, fire, steam;
        int explosions = 0; ///< Steam explosions since the start
        std::string error;  ///< Message of the last failed command or step (empty when all went well)
        int failures = 0;   ///< Failed commands and steps so far: a repeated message still counts
    };

    explicit MaterialSimulation(const Eigen::MatrixXd& rock, const MaterialParams& params = {},
                                double stepsPerSecond = 30.0);
    ~MaterialSimulation();

    void setRunning(bool running);
    bool isRunning() const { return m_running; }

    void addMaterial(Material m, double row, double col, double radius, float amount);
    void sculpt(const SculptDab& dab);
    void setRock(const Eigen::MatrixXd& rock); ///< Same size as the world; materials stay
    void clearMaterials();
    void setWind(const Eigen::Vector2f& wind); ///< Cells per second (x along columns, y along rows)

    /// Most recent published frame (never null).
    std::shared_ptr<const Snapshot> latest() const;

    MaterialSimulation(const MaterialSimulation&) = delete;
    MaterialSimulation& operator=(const MaterialSimulation&) = delete;

private:
    using Command = std::function<void(MaterialWorld&)>;

    void enqueue(Command command);
    void loop();
    void publish();
    template <typename F> bool guarded(F&& action); ///< Runs action, keeping its exception as m_error

    MaterialWorld m_world; ///< Only touched by the worker thread after construction
    const double m_stepSeconds;
    std::atomic<bool> m_running{false};
    std::atomic<bool> m_quit{false};

    mutable std::mutex m_mutex; ///< Guards m_commands, m_latest and the wake-up
    std::condition_variable m_wake;
    std::vector<Command> m_commands;
    std::shared_ptr<const Snapshot> m_latest;
    std::uint64_t m_frame = 0;
    std::string m_error; ///< Only touched by the simulation thread
    int m_failures = 0;  ///< Only touched by the simulation thread

    std::thread m_thread; ///< Last member: starts after everything above exists
};

} // namespace terrain

#endif // MATERIALSIMULATION_H
