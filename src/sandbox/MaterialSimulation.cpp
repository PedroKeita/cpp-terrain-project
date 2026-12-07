/**
 * @file MaterialSimulation.cpp
 * @brief Threaded MaterialWorld runner (see MaterialSimulation.h).
 */

#include "terrain-generator/sandbox/MaterialSimulation.h"

#include <chrono>

namespace terrain {

MaterialSimulation::MaterialSimulation(const Eigen::MatrixXd& rock, const MaterialParams& params, double stepsPerSecond)
    : m_world(rock, params),
      m_stepSeconds(1.0 / stepsPerSecond) {
    publish();
    m_thread = std::thread(&MaterialSimulation::loop, this);
}

MaterialSimulation::~MaterialSimulation() {
    m_quit = true;
    m_wake.notify_all();
    if (m_thread.joinable()) m_thread.join();
}

void MaterialSimulation::setRunning(bool running) {
    m_running = running;
    m_wake.notify_all();
}

void MaterialSimulation::addMaterial(Material m, double row, double col, double radius, float amount) {
    enqueue([=](MaterialWorld& w) { w.add(m, row, col, radius, amount); });
}

void MaterialSimulation::sculpt(const SculptDab& dab) {
    enqueue([dab](MaterialWorld& w) {
        const Eigen::MatrixXd rock = w.layer(Material::Rock).cast<double>().matrix();
        w.setRock(applySculptDab(rock, dab));
    });
}

void MaterialSimulation::setRock(const Eigen::MatrixXd& rock) {
    enqueue([rock](MaterialWorld& w) { w.setRock(rock); });
}

void MaterialSimulation::setWind(const Eigen::Vector2f& wind) {
    enqueue([wind](MaterialWorld& w) { w.setWind(wind); });
}

void MaterialSimulation::clearMaterials() {
    enqueue([](MaterialWorld& w) { w.clearMaterials(); });
}

std::shared_ptr<const MaterialSimulation::Snapshot> MaterialSimulation::latest() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_latest;
}

void MaterialSimulation::enqueue(Command command) {
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_commands.push_back(std::move(command));
    }
    m_wake.notify_all();
}

void MaterialSimulation::publish() {
    auto snap = std::make_shared<Snapshot>();
    snap->surface = m_world.surfaceHeights();
    snap->sand = m_world.layer(Material::Sand);
    snap->water = m_world.layer(Material::Water);
    snap->lava = m_world.layer(Material::Lava);
    snap->ice = m_world.layer(Material::Ice);
    snap->glass = m_world.layer(Material::Glass);
    snap->ash = m_world.layer(Material::Ash);
    snap->fire = m_world.layer(Material::Fire);
    snap->steam = m_world.layer(Material::Steam);
    snap->explosions = m_world.explosions();
    snap->error = m_error;
    snap->failures = m_failures;
    std::lock_guard<std::mutex> lock(m_mutex);
    snap->frame = ++m_frame;
    m_latest = std::move(snap);
}

template <typename F> bool MaterialSimulation::guarded(F&& action) {
    try {
        action();
        return true;
    } catch (const std::exception& e) {
        m_error = e.what();
    } catch (...) {
        m_error = "unknown error";
    }
    ++m_failures;
    return false;
}

void MaterialSimulation::loop() {
    using Clock = std::chrono::steady_clock;
    const auto period = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(m_stepSeconds));
    auto next = Clock::now();

    while (!m_quit) {
        std::vector<Command> commands;
        {
            std::unique_lock<std::mutex> lock(m_mutex);
            // Paused: sleep until a command arrives. Running: sleep until the next tick.
            if (m_running)
                m_wake.wait_until(lock, next, [this] { return m_quit.load(); });
            else
                m_wake.wait(lock, [this] { return m_quit || m_running || !m_commands.empty(); });
            commands.swap(m_commands);
        }
        if (m_quit) break;

        // An exception escaping this thread would call std::terminate and close the app.
        // A failed command is dropped and reported; the simulation keeps going.
        for (const Command& c : commands) guarded([&] { c(m_world); });
        bool changed = !commands.empty();
        if (m_running && Clock::now() >= next) {
            // A step that fails would fail again on every tick: pause until the user restarts
            if (!guarded([&] { m_world.step(static_cast<float>(m_stepSeconds)); })) m_running = false;
            next += period;
            if (next < Clock::now()) next = Clock::now() + period; // fell behind: don't spiral
            changed = true;
        }
        if (changed) publish();
    }
}

} // namespace terrain
