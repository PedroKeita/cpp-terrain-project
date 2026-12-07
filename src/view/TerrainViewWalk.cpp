/**
 * @file TerrainViewWalk.cpp
 * @brief First-person walk mode of TerrainView: input, physics tick and HUD.
 */

#include "view/TerrainView.h"

#include <QCursor>
#include <QKeyEvent>
#include <QPainter>
#include <QPolygonF>
#include <algorithm>

namespace {

constexpr float kLookSpeed = 0.0035f;  ///< Radians per pixel
constexpr float kMaxLookPitch = 1.45f;
constexpr float kMaxTickSeconds = 0.05f;
constexpr float kPickReach = 0.05f;

} // namespace

void TerrainView::setWalkMode(bool walking) {
    if (walking == m_walking || (walking && !hasTerrain())) {
        emit walkModeChanged(m_walking);
        return;
    }
    if (walking && m_sculpting) setSculptMode(false);
    m_walking = walking;
    m_keys.clear();
    if (walking) {
        m_walker = terrain::spawnWalker(m_field, m_waterZ);
        m_walker.yaw = 1.5708f;  // look "up" the sketch, like the default orbit view
        m_flowersPicked = 0;
        setCursor(Qt::BlankCursor);
        setMouseTracking(true);
        setFocus();
        QCursor::setPos(mapToGlobal(rect().center()));
        m_walkClock.start();
        m_walkTimer.start();
    } else {
        m_walkTimer.stop();
        setMouseTracking(false);
        unsetCursor();
    }
    emit walkModeChanged(m_walking);
    update();
}

void TerrainView::walkLook(const QPoint& pos) {
    const QPoint centre = rect().center();
    const QPoint delta = pos - centre;
    if (delta.isNull()) return;  // the event caused by re-centring
    m_walker.yaw -= delta.x() * kLookSpeed;
    m_walker.pitch = std::clamp(m_walker.pitch - delta.y() * kLookSpeed, -kMaxLookPitch, kMaxLookPitch);
    QCursor::setPos(mapToGlobal(centre));
}

terrain::WalkInput TerrainView::walkInput() const {
    auto held = [this](int a, int b) { return m_keys.contains(a) || m_keys.contains(b); };
    terrain::WalkInput in;
    in.forward = (held(Qt::Key_W, Qt::Key_Up) ? 1.0f : 0.0f) - (held(Qt::Key_S, Qt::Key_Down) ? 1.0f : 0.0f);
    in.strafe = (held(Qt::Key_D, Qt::Key_Right) ? 1.0f : 0.0f) - (held(Qt::Key_A, Qt::Key_Left) ? 1.0f : 0.0f);
    in.run = m_keys.contains(Qt::Key_Shift);
    in.jump = m_jumpQueued;
    return in;
}

void TerrainView::walkTick() {
    const float dt = std::min(m_walkClock.restart() / 1000.0f, kMaxTickSeconds);
    terrain::stepWalker(m_walker, walkInput(), dt, m_field, m_waterZ);
    m_jumpQueued = false;
    if (!m_animals.empty()) {
        terrain::stepWildlife(m_animals, m_walker.feet.head<2>(), dt, m_field, m_waterZ);
        fillDecorBatch(terrain::DecorKind::Sheep);
        fillDecorBatch(terrain::DecorKind::Deer);
    }
    update();
}

void TerrainView::keyPressEvent(QKeyEvent* e) {
    if (!m_walking) {
        QOpenGLWidget::keyPressEvent(e);
        return;
    }
    if (e->isAutoRepeat()) return;
    switch (e->key()) {
    case Qt::Key_Escape:
        setWalkMode(false);
        return;
    case Qt::Key_Space:
        m_jumpQueued = true;
        return;
    case Qt::Key_E: {
        const int picked = terrain::pickFlowers(m_flowers, m_walker, kPickReach);
        if (picked > 0) {
            m_flowersPicked += picked;
            fillDecorBatch(terrain::DecorKind::Flower);
        }
        return;
    }
    default:
        m_keys.insert(e->key());
    }
}

void TerrainView::keyReleaseEvent(QKeyEvent* e) {
    if (!m_walking || e->isAutoRepeat()) {
        QOpenGLWidget::keyReleaseEvent(e);
        return;
    }
    m_keys.remove(e->key());
}

void TerrainView::focusOutEvent(QFocusEvent* e) {
    m_keys.clear();  // avoid walking forever after alt-tab
    QOpenGLWidget::focusOutEvent(e);
}

void TerrainView::drawWalkHud() {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QPointF c = rect().center();
    p.setPen(QPen(QColor(255, 255, 255, 220), 2));
    p.drawLine(c + QPointF(-7, 0), c + QPointF(7, 0));
    p.drawLine(c + QPointF(0, -7), c + QPointF(0, 7));

    const QString status = m_walker.swimming ? "Swimming" : "Walking";
    const QString text = QString("%1  |  Flowers picked: %2\n"
                                 "WASD move  Shift run  Space jump  E pick flower  Esc exit")
                             .arg(status).arg(m_flowersPicked);
    const QRectF box(12, 12, 430, 48);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 120));
    p.drawRoundedRect(box, 8, 8);
    p.setPen(Qt::white);
    p.drawText(box.adjusted(10, 4, -10, -4), Qt::AlignVCenter | Qt::AlignLeft, text);
}

void TerrainView::setWindIndicator(const QVector2D& direction, float strength) {
    m_windDirection = direction;
    m_windStrength = strength;
    update();
}

void TerrainView::drawWindArrow() {
    if (m_windStrength <= 0.0f || m_windDirection.isNull()) return;
    // Project the wind direction from the ground plane to the screen
    const QMatrix4x4 vp = viewProjection();
    const QVector3D a = vp.map(QVector3D(m_target.x(), m_target.y(), 0.0f));
    const QVector3D b = vp.map(QVector3D(m_target.x() + m_windDirection.x() * 0.2f,
                                         m_target.y() + m_windDirection.y() * 0.2f, 0.0f));
    QVector2D screen(b.x() - a.x(), a.y() - b.y());  // NDC y points up, screen y down
    if (screen.lengthSquared() < 1e-8f) return;
    screen.normalize();

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QPointF centre(width() - 48.0, 48.0);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 90));
    p.drawEllipse(centre, 34, 34);
    const float length = 12.0f + 18.0f * m_windStrength;
    const QPointF tip = centre + QPointF(screen.x(), screen.y()) * length;
    const QPointF tail = centre - QPointF(screen.x(), screen.y()) * length;
    const QPointF side(-screen.y() * 7.0, screen.x() * 7.0);
    const QPointF back = tip - QPointF(screen.x(), screen.y()) * 11.0;
    p.setPen(QPen(QColor(255, 255, 255, 230), 3, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(tail, back);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 230));
    p.drawPolygon(QPolygonF({tip, back + side, back - side}));
    QFont f = font();
    f.setPixelSize(11);
    p.setFont(f);
    p.setPen(QColor(255, 255, 255, 200));
    p.drawText(QRectF(centre.x() - 34, centre.y() + 36, 68, 16), Qt::AlignCenter, "wind");
}

void TerrainView::drawEmptyHint() {
    QPainter p(this);
    QFont f = font();
    f.setPixelSize(15);
    p.setFont(f);
    p.setPen(QColor(40, 55, 80, 170));
    p.drawText(rect(), Qt::AlignCenter, "Your terrain appears here\nas you draw on the sketch");
}
