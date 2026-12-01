#include "Models.hpp"
#include "ParkingSystem.hpp"

#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QEasingCurve>
#include <QFont>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QParallelAnimationGroup>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QScrollArea>
#include <QShortcut>
#include <QStackedWidget>
#include <QStyleFactory>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QVariantAnimation>
#include <QWidget>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <functional>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {

constexpr const char* kDataFile = "parking_data.txt";

QString toQ(const std::string& s) {
    return QString::fromStdString(s);
}

QFont monoFont(int ptSize, bool bold = false) {
    QFont f("JetBrains Mono");
    f.setStyleHint(QFont::Monospace);
    f.setPointSize(ptSize);
    f.setBold(bold);
    return f;
}

std::string toLowerCopy(std::string_view sv) {
    std::string out(sv);
    for (char& ch : out) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return out;
}

std::vector<std::string> tokenizeWords(const std::string& input) {
    std::istringstream iss(input);
    std::vector<std::string> tokens;
    std::string tok;
    while (iss >> tok) {
        tokens.push_back(tok);
    }
    return tokens;
}

double parseHoursText(const QString& text) {
    const QString t = text.trimmed();
    if (t.isEmpty() || t.startsWith("Live", Qt::CaseInsensitive)) {
        return 0.0;
    }
    std::string num;
    for (QChar ch : t) {
        if (ch.isDigit() || ch == '.') {
            num.push_back(ch.toLatin1());
        } else if (!num.empty()) {
            break;
        }
    }
    if (num.empty()) return 0.0;
    try {
        return std::stod(num);
    } catch (...) {
        return 0.0;
    }
}

void styleCleanTable(QTableWidget* tbl) {
    tbl->setAlternatingRowColors(false);
    tbl->setShowGrid(false);
    tbl->verticalHeader()->setVisible(false);
    tbl->verticalHeader()->setDefaultSectionSize(36);
    tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tbl->setSelectionBehavior(QAbstractItemView::SelectRows);
    tbl->setFocusPolicy(Qt::NoFocus);
}

// ============================================================================
// 1. Live Beacon Dot (gentle concentric radar ring for live gate/queue)
// ============================================================================
class LiveBeaconDot final : public QWidget {
public:
    explicit LiveBeaconDot(QColor color = QColor("#22C55E"), QWidget* parent = nullptr)
        : QWidget(parent), color_(std::move(color)) {
        setFixedSize(16, 16);
        auto* anim = new QVariantAnimation(this);
        anim->setStartValue(0.0);
        anim->setEndValue(1.0);
        anim->setDuration(1800);
        anim->setLoopCount(-1);
        connect(anim, &QVariantAnimation::valueChanged, [this](const QVariant& v) {
            phase_ = v.toDouble();
            update();
        });
        anim->start();
    }

    void setColor(const QColor& c) {
        color_ = c;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const QPointF center(width() / 2.0, height() / 2.0);

        // Expanding radar ring
        const qreal radius = 3.0 + phase_ * 5.0;
        QColor ring = color_;
        ring.setAlphaF(std::max(0.0, 0.55 * (1.0 - phase_)));
        p.setPen(QPen(ring, 1.4));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(center, radius, radius);

        // Solid core dot
        p.setPen(Qt::NoPen);
        p.setBrush(color_);
        p.drawEllipse(center, 3.2, 3.2);
    }

private:
    QColor color_;
    double phase_{0.0};
};

// ============================================================================
// 2. Animated Gate Barrier Arm & Live Occupancy Ring (World Signature!)
// ============================================================================
class GateBarrierWidget final : public QWidget {
public:
    explicit GateBarrierWidget(QWidget* parent = nullptr) : QWidget(parent) {
        setFixedSize(116, 40);

        armAnim_ = new QVariantAnimation(this);
        armAnim_->setDuration(280);
        armAnim_->setEasingCurve(QEasingCurve::OutBack);
        connect(armAnim_, &QVariantAnimation::valueChanged, [this](const QVariant& v) {
            armAngle_ = v.toDouble();
            update();
        });

        occAnim_ = new QVariantAnimation(this);
        occAnim_->setDuration(380);
        occAnim_->setEasingCurve(QEasingCurve::OutCubic);
        connect(occAnim_, &QVariantAnimation::valueChanged, [this](const QVariant& v) {
            occRatio_ = v.toDouble();
            update();
        });

        holdTimer_ = new QTimer(this);
        holdTimer_->setSingleShot(true);
        connect(holdTimer_, &QTimer::timeout, [this]() {
            armAnim_->stop();
            armAnim_->setDuration(340);
            armAnim_->setEasingCurve(QEasingCurve::InOutCubic);
            armAnim_->setStartValue(armAngle_);
            armAnim_->setEndValue(0.0);
            armAnim_->start();
        });
    }

    void triggerBarrierOpen() {
        holdTimer_->stop();
        armAnim_->stop();
        armAnim_->setDuration(260);
        armAnim_->setEasingCurve(QEasingCurve::OutBack);
        armAnim_->setStartValue(armAngle_);
        armAnim_->setEndValue(72.0);
        armAnim_->start();
        holdTimer_->start(750);
    }

    void setOccupancy(double targetRatio, bool animate = true) {
        targetRatio = std::clamp(targetRatio, 0.0, 1.0);
        if (!animate) {
            occAnim_->stop();
            occRatio_ = targetRatio;
            update();
            return;
        }
        if (std::abs(targetRatio - occRatio_) < 0.001) return;
        occAnim_->stop();
        occAnim_->setStartValue(occRatio_);
        occAnim_->setEndValue(targetRatio);
        occAnim_->start();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        // Left: Occupancy ring gauge
        const QRectF ringRect(4, 6, 28, 28);
        p.setPen(QPen(QColor("#272B36"), 3.2, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(ringRect, 0, 360 * 16);

        const QColor arcColor = (occRatio_ >= 0.85) ? QColor("#F59E0B") : QColor("#22C55E");
        p.setPen(QPen(arcColor, 3.2, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(ringRect, 90 * 16, -static_cast<int>(occRatio_ * 360.0 * 16.0));

        p.setFont(monoFont(8, true));
        p.setPen(QColor("#E2E8F0"));
        p.drawText(ringRect, Qt::AlignCenter, QString("%1%").arg(static_cast<int>(occRatio_ * 100.0)));

        // Right: Animated Parking Gate Barrier Post & Boom Arm
        const qreal pivotX = 50.0;
        const qreal pivotY = 27.0;

        // Post base
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#333947"));
        p.drawRoundedRect(QRectF(44, 18, 12, 18), 3, 3);

        // Gate status LED on post
        p.setBrush(armAngle_ > 15.0 ? QColor("#22C55E") : QColor("#F59E0B"));
        p.drawEllipse(QPointF(50, 22), 2.3, 2.3);

        // Rotating Boom Arm
        p.save();
        p.translate(pivotX, pivotY);
        p.rotate(-armAngle_);
        const QRectF armRect(0, -2.5, 58, 5.0);
        p.setBrush(QColor("#E2E8F0"));
        p.drawRoundedRect(armRect, 2.5, 2.5);

        // Amber safety stripes on boom arm
        p.setBrush(QColor("#F59E0B"));
        for (int x = 10; x < 52; x += 14) {
            p.drawRect(QRectF(x, -2.5, 6, 5.0));
        }
        p.restore();
    }

private:
    QVariantAnimation* armAnim_{nullptr};
    QVariantAnimation* occAnim_{nullptr};
    QTimer* holdTimer_{nullptr};
    double armAngle_{0.0};
    double occRatio_{0.0};
};

// ============================================================================
// 3. Rolling Odometer Number Label
// ============================================================================
class RollingNumberLabel final : public QLabel {
public:
    RollingNumberLabel(QString prefix, QString suffix, QWidget* parent = nullptr)
        : QLabel(parent), prefix_(std::move(prefix)), suffix_(std::move(suffix)) {
        anim_ = new QVariantAnimation(this);
        anim_->setDuration(300);
        anim_->setEasingCurve(QEasingCurve::OutCubic);
        connect(anim_, &QVariantAnimation::valueChanged, [this](const QVariant& v) {
            currentVal_ = v.toInt();
            setText(QString("%1%2%3").arg(prefix_).arg(currentVal_).arg(suffix_));
        });
        setText(QString("%1%2%3").arg(prefix_).arg(0).arg(suffix_));
    }

    void setValue(int target, bool animate = true) {
        if (!animate) {
            anim_->stop();
            currentVal_ = target;
            targetVal_ = target;
            setText(QString("%1%2%3").arg(prefix_).arg(target).arg(suffix_));
            return;
        }
        if (target == targetVal_) return;
        targetVal_ = target;
        anim_->stop();
        anim_->setStartValue(currentVal_);
        anim_->setEndValue(target);
        anim_->start();
    }

private:
    QString prefix_;
    QString suffix_;
    QVariantAnimation* anim_{nullptr};
    int currentVal_{0};
    int targetVal_{0};
};

// ============================================================================
// 4. Animated Parking Stall Tile (Hover lift + Selection ring + Arrival Ripple)
// ============================================================================
class ParkingBayTile final : public QWidget {
public:
    ParkingBayTile(std::string slotId,
                   pms::VehicleType type,
                   pms::SlotStatus status,
                   std::string plate,
                   std::string owner,
                   int sessionId,
                   bool selected,
                   bool pulseOnSpawn,
                   std::function<void()> onClick,
                   QWidget* parent = nullptr)
        : QWidget(parent),
          slotId_(std::move(slotId)),
          type_(type),
          status_(status),
          plate_(std::move(plate)),
          owner_(std::move(owner)),
          sessionId_(sessionId),
          selected_(selected),
          onClick_(std::move(onClick)) {
        setFixedHeight(96);
        setMinimumWidth(168);
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_Hover, true);

        hoverAnim_ = new QVariantAnimation(this);
        hoverAnim_->setDuration(140);
        hoverAnim_->setEasingCurve(QEasingCurve::OutCubic);
        connect(hoverAnim_, &QVariantAnimation::valueChanged, [this](const QVariant& v) {
            hoverT_ = v.toDouble();
            update();
        });

        if (pulseOnSpawn) {
            pulseT_ = 1.0;
            auto* pulse = new QVariantAnimation(this);
            pulse->setStartValue(1.0);
            pulse->setEndValue(0.0);
            pulse->setDuration(700);
            pulse->setEasingCurve(QEasingCurve::OutCubic);
            connect(pulse, &QVariantAnimation::valueChanged, [this](const QVariant& v) {
                pulseT_ = v.toDouble();
                update();
            });
            pulse->start(QAbstractAnimation::DeleteWhenStopped);
        }
    }

protected:
    void enterEvent(QEnterEvent*) override {
        hoverAnim_->stop();
        hoverAnim_->setStartValue(hoverT_);
        hoverAnim_->setEndValue(1.0);
        hoverAnim_->start();
    }
    void leaveEvent(QEvent*) override {
        hoverAnim_->stop();
        hoverAnim_->setStartValue(hoverT_);
        hoverAnim_->setEndValue(0.0);
        hoverAnim_->start();
    }
    void mouseReleaseEvent(QMouseEvent* event) override {
        const bool clicked = (event->button() == Qt::LeftButton && rect().contains(event->pos()));
        auto cb = onClick_;
        QWidget::mouseReleaseEvent(event);
        if (clicked && cb) {
            QTimer::singleShot(0, std::move(cb));
        }
    }

    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        // Subtle 2px optical lift on hover
        const qreal lift = -2.0 * hoverT_;
        const QRectF r = QRectF(rect()).adjusted(2.0, 3.0 + lift, -2.0, -3.0 + lift);

        QColor bg("#181B22");
        QColor border("#272C37");
        QColor dotColor("#22C55E");
        QString statusLabel = "FREE";

        if (status_ == pms::SlotStatus::Occupied) {
            bg = QColor("#1B2029");
            dotColor = QColor("#38BDF8");
            statusLabel = "PARKED";
        } else if (status_ == pms::SlotStatus::Unavailable) {
            bg = QColor("#15171C");
            border = QColor("#22252D");
            dotColor = QColor("#EF4444");
            statusLabel = "MAINT";
        }

        if (hoverT_ > 0.01 && !selected_) {
            bg = QColor(
                static_cast<int>(bg.red() + 8 * hoverT_),
                static_cast<int>(bg.green() + 10 * hoverT_),
                static_cast<int>(bg.blue() + 13 * hoverT_));
            border = QColor("#3E4656");
        }
        if (selected_) {
            bg = QColor("#202531");
            border = QColor("#F59E0B"); // Signal Amber selection
        }

        QPainterPath path;
        path.addRoundedRect(r, 10.0, 10.0);
        p.fillPath(path, bg);

        // Arrival / state-change highlight sweep
        if (pulseT_ > 0.01) {
            QColor flash = dotColor;
            flash.setAlphaF(0.24 * pulseT_);
            p.fillPath(path, flash);
        }

        // Painted asphalt stall side-stripe marker
        p.save();
        p.setClipPath(path);
        QColor stripe = status_ == pms::SlotStatus::Occupied ? QColor("#38BDF8")
                        : (status_ == pms::SlotStatus::Free ? QColor("#22C55E") : QColor("#EF4444"));
        stripe.setAlphaF(selected_ ? 0.95 : (0.35 + 0.45 * hoverT_));
        p.fillRect(QRectF(r.left(), r.top(), 3.5, r.height()), stripe);
        p.restore();

        p.setPen(QPen(border, selected_ ? 1.6 : 1.0));
        p.drawPath(path);

        // Top row: Monospace bay ID + status dot
        p.setFont(monoFont(11, true));
        p.setPen(status_ == pms::SlotStatus::Unavailable ? QColor("#71717A") : QColor("#F4F4F5"));
        p.drawText(QRectF(r.left() + 14, r.top() + 10, 80, 20),
                   Qt::AlignLeft | Qt::AlignVCenter,
                   toQ(slotId_));

        p.setFont(QFont("Sans Serif", 8, QFont::DemiBold));
        const int lw = p.fontMetrics().horizontalAdvance(statusLabel);
        const qreal dotX = r.right() - 12 - lw - 12;
        p.setBrush(dotColor);
        p.setPen(Qt::NoPen);
        p.drawEllipse(QRectF(dotX, r.top() + 17, 6.0, 6.0));
        p.setPen(QColor("#94A3B8"));
        p.drawText(QRectF(dotX + 9, r.top() + 10, lw + 4, 20),
                   Qt::AlignLeft | Qt::AlignVCenter,
                   statusLabel);

        // Body row
        if (status_ == pms::SlotStatus::Occupied) {
            p.setFont(monoFont(11, true));
            p.setPen(QColor("#F8FAFC"));
            p.drawText(QRectF(r.left() + 14, r.top() + 40, r.width() - 26, 20),
                       Qt::AlignLeft | Qt::AlignVCenter,
                       toQ(plate_));

            p.setFont(QFont("Sans Serif", 9));
            p.setPen(QColor("#8B95A5"));
            const QString meta = QString("#%1 · %2").arg(sessionId_).arg(toQ(owner_));
            const QString elided = p.fontMetrics().elidedText(meta, Qt::ElideRight, static_cast<int>(r.width() - 26));
            p.drawText(QRectF(r.left() + 14, r.top() + 62, r.width() - 26, 16),
                       Qt::AlignLeft | Qt::AlignVCenter,
                       elided);
        } else if (status_ == pms::SlotStatus::Free) {
            p.setFont(QFont("Sans Serif", 9, QFont::DemiBold));
            p.setPen(QColor("#94A3B8"));
            const QString rate = (type_ == pms::VehicleType::TwoWheeler) ? "2W · Rs 20/hr" : "4W · Rs 40/hr";
            p.drawText(QRectF(r.left() + 14, r.top() + 58, r.width() - 26, 18),
                       Qt::AlignLeft | Qt::AlignVCenter,
                       rate);
        } else {
            p.setFont(QFont("Sans Serif", 9));
            p.setPen(QColor("#64748B"));
            p.drawText(QRectF(r.left() + 14, r.top() + 58, r.width() - 26, 18),
                       Qt::AlignLeft | Qt::AlignVCenter,
                       "Unavailable");
        }
    }

private:
    std::string slotId_;
    pms::VehicleType type_;
    pms::SlotStatus status_;
    std::string plate_;
    std::string owner_;
    int sessionId_{0};
    bool selected_{false};
    double hoverT_{0.0};
    double pulseT_{0.0};
    QVariantAnimation* hoverAnim_{nullptr};
    std::function<void()> onClick_;
};

// ============================================================================
// 5. Thermal Gate Checkout Receipt Card (World Moment!)
// ============================================================================
class ThermalReceiptCard final : public QFrame {
public:
    explicit ThermalReceiptCard(QWidget* parent = nullptr) : QFrame(parent) {
        setObjectName("receiptCard");
        auto* lay = new QVBoxLayout(this);
        lay->setContentsMargins(16, 14, 16, 14);
        lay->setSpacing(6);

        auto* hdr = new QLabel("GATE CHECKOUT SLIP");
        hdr->setFont(monoFont(9, true));
        hdr->setStyleSheet("color: #F59E0B; letter-spacing: 0.8px;");
        lay->addWidget(hdr);

        plateLbl_ = new QLabel("RJ14AB1234");
        plateLbl_->setFont(monoFont(14, true));
        plateLbl_->setStyleSheet("color: #F8FAFC;");
        lay->addWidget(plateLbl_);

        metaLbl_ = new QLabel("Bay S-04 · Session #103 · Rohan Gupta");
        metaLbl_->setWordWrap(true);
        metaLbl_->setStyleSheet("color: #94A3B8; font-size: 12px;");
        lay->addWidget(metaLbl_);

        lay->addSpacing(4);
        auto* tearLine = new QFrame();
        tearLine->setFixedHeight(1);
        tearLine->setStyleSheet("border-top: 1px dashed #333A48; background: transparent;");
        lay->addWidget(tearLine);
        lay->addSpacing(4);

        auto* totalRow = new QHBoxLayout();
        durationLbl_ = new QLabel("3 hr billed");
        durationLbl_->setFont(monoFont(10, false));
        durationLbl_->setStyleSheet("color: #94A3B8;");
        feeLbl_ = new QLabel("Rs 80");
        feeLbl_->setFont(monoFont(16, true));
        feeLbl_->setStyleSheet("color: #F59E0B;");
        totalRow->addWidget(durationLbl_);
        totalRow->addStretch();
        totalRow->addWidget(feeLbl_);
        lay->addLayout(totalRow);
    }

    void setReceiptData(const QString& plate, const QString& meta, const QString& dur, const QString& fee) {
        plateLbl_->setText(plate);
        metaLbl_->setText(meta);
        durationLbl_->setText(dur);
        feeLbl_->setText(fee);
    }

private:
    QLabel* plateLbl_{nullptr};
    QLabel* metaLbl_{nullptr};
    QLabel* durationLbl_{nullptr};
    QLabel* feeLbl_{nullptr};
};

// ============================================================================
// 6. Smooth Fade-and-Slide Switcher for Pages
// ============================================================================
void animateSlideIn(QWidget* w) {
    if (!w) return;
    for (auto* existing : w->findChildren<QPropertyAnimation*>()) {
        if (existing->propertyName() == "pos") {
            existing->stop();
        }
    }
    auto* anim = new QPropertyAnimation(w, "pos", w);
    anim->setDuration(190);
    anim->setStartValue(QPoint(0, 10));
    anim->setEndValue(QPoint(0, 0));
    anim->setEasingCurve(QEasingCurve::OutCubic);
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}

void animateOpacityReveal(QWidget* w, QGraphicsOpacityEffect* eff) {
    if (!w || !eff) return;
    for (auto* existing : w->findChildren<QPropertyAnimation*>()) {
        if (existing->propertyName() == "opacity") {
            existing->stop();
        }
    }
    auto* anim = new QPropertyAnimation(eff, "opacity", w);
    anim->setDuration(200);
    anim->setStartValue(0.2);
    anim->setEndValue(1.0);
    anim->setEasingCurve(QEasingCurve::OutCubic);
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}

QWidget* makeQuietEmpty(const QString& title, const QString& desc) {
    auto* w = new QWidget();
    auto* lay = new QVBoxLayout(w);
    lay->setContentsMargins(24, 48, 24, 48);
    lay->setSpacing(6);
    lay->setAlignment(Qt::AlignCenter);
    auto* t = new QLabel(title);
    t->setAlignment(Qt::AlignCenter);
    t->setStyleSheet("color: #E2E8F0; font-size: 13px; font-weight: 600;");
    auto* d = new QLabel(desc);
    d->setAlignment(Qt::AlignCenter);
    d->setWordWrap(true);
    d->setMaximumWidth(320);
    d->setStyleSheet("color: #71717A; font-size: 12px;");
    lay->addWidget(t);
    lay->addWidget(d);
    return w;
}

class ParkingGateWindow final : public QMainWindow {
public:
    explicit ParkingGateWindow(QWidget* parent = nullptr) : QMainWindow(parent) {
        setWindowTitle("RTU Parking Gate — C++20 DSA");
        resize(1240, 760);
        setMinimumSize(1020, 640);
        applyTheme();
        buildUi();
        refreshAll(false);
    }

    void setupPreview(int pageIdx, const std::string& selectSlotId = "") {
        sys_.loadDemoScenario();
        refreshAll(false);
        if (!selectSlotId.empty()) {
            selectSlot(selectSlotId, false);
        }
        switchPage(pageIdx, false);
    }

    void runSmokeTest() {
        executeCommand("demo");
        // Simulate real mouse click on a ParkingBayTile (verifies deferred delete safety)
        if (QLayoutItem* item = zone4WGrid_->itemAt(0)) {
            if (QWidget* tile = item->widget()) {
                const QPointF pt(tile->width() / 2.0, tile->height() / 2.0);
                QMouseEvent pressEv(QEvent::MouseButtonPress, pt, pt, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                QMouseEvent relEv(QEvent::MouseButtonRelease, pt, pt, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                QApplication::sendEvent(tile, &pressEv);
                QApplication::sendEvent(tile, &relEv);
                QApplication::processEvents();
            }
        }
        executeCommand("park RJ14TEST99 Tester 4W");
        executeCommand("undo");
        executeCommand("find RJ14AB1234");
        executeCommand("sort fee");
        executeCommand("add slot S-99 2W");
        executeCommand("maint S-99");
        executeCommand("remove slot S-99");
        executeCommand("lot");
    }

private:
    pms::ParkingSystem sys_;
    std::string selectedSlotId_;
    std::string pulseSlotId_;
    int lotFilter_{0};
    int lotViewMode_{0};

    // Shell & Nav
    QButtonGroup* navGroup_{nullptr};
    QStackedWidget* pageStack_{nullptr};

    // Top Header Telemetry + Gate Barrier
    QLabel* pageTitleLbl_{nullptr};
    GateBarrierWidget* barrierWidget_{nullptr};
    RollingNumberLabel* statFreeLbl_{nullptr};
    RollingNumberLabel* statOccLbl_{nullptr};
    RollingNumberLabel* statQueueLbl_{nullptr};
    RollingNumberLabel* statRevLbl_{nullptr};

    // Quick Command Bar & Animated Toast
    QLineEdit* cmdInput_{nullptr};
    QFrame* toastBar_{nullptr};
    QGraphicsOpacityEffect* toastOpacity_{nullptr};
    QLabel* toastLbl_{nullptr};
    QPushButton* toastUndoBtn_{nullptr};
    QTimer* toastTimer_{nullptr};

    // Page 0: Live Lot
    QButtonGroup* filterChips_{nullptr};
    QButtonGroup* viewToggle_{nullptr};
    QStackedWidget* lotContentStack_{nullptr};
    QLabel* zone2WHdr_{nullptr};
    QWidget* zone2WWrap_{nullptr};
    QGridLayout* zone2WGrid_{nullptr};
    QLabel* zone4WHdr_{nullptr};
    QWidget* zone4WWrap_{nullptr};
    QGridLayout* zone4WGrid_{nullptr};
    QLabel* lotEmptyFilterLbl_{nullptr};
    QTableWidget* lotTable_{nullptr};

    // Right Gate Panel
    QButtonGroup* gateModeGroup_{nullptr};
    QPushButton* gateModeEntryBtn_{nullptr};
    QPushButton* gateModeExitBtn_{nullptr};
    QStackedWidget* gateStack_{nullptr};

    QLabel* entryContextLbl_{nullptr};
    QLineEdit* entryPlate_{nullptr};
    QLineEdit* entryOwner_{nullptr};
    QComboBox* entryType_{nullptr};
    QCheckBox* entryAutoQ_{nullptr};
    QLabel* entryErrLbl_{nullptr};
    QPushButton* btnPark_{nullptr};

    QLineEdit* exitPlate_{nullptr};
    QComboBox* exitHoursCombo_{nullptr};
    ThermalReceiptCard* receiptCard_{nullptr};
    QLabel* exitErrLbl_{nullptr};

    QLabel* maintSlotLbl_{nullptr};
    QPushButton* maintRestoreBtn_{nullptr};

    // Page 1: Queues
    QStackedWidget* q2Stack_{nullptr};
    QStackedWidget* q4Stack_{nullptr};
    QTableWidget* q2Table_{nullptr};
    QTableWidget* q4Table_{nullptr};
    QLineEdit* qCancelInput_{nullptr};

    // Page 2: Stack
    QStackedWidget* stackPageContent_{nullptr};
    QTableWidget* stackTable_{nullptr};

    // Page 3: Search & Sort
    QComboBox* searchMode_{nullptr};
    QLineEdit* searchQuery_{nullptr};
    QLabel* searchResultLbl_{nullptr};
    QComboBox* sortMode_{nullptr};
    QLabel* sortMetricsLbl_{nullptr};
    QStackedWidget* sortContent_{nullptr};
    QTableWidget* sortTable_{nullptr};

    // Page 4: Manage Slots
    QLineEdit* adminSlotInput_{nullptr};
    QComboBox* adminTypeInput_{nullptr};
    QLabel* adminErrLbl_{nullptr};
    QTableWidget* adminTable_{nullptr};

    void applyTheme() {
        setStyleSheet(
            "QMainWindow { background: #111317; color: #F4F4F5; }"
            "QWidget { color: #E2E8F0; font-family: 'Noto Sans', 'Liberation Sans', sans-serif; }"
            "QFrame#sidebar { background: #15181E; border-right: 1px solid #242934; }"
            "QFrame#topHeader { background: #111317; border-bottom: 1px solid #242934; }"
            "QFrame#gatePanel { background: #15181E; border-left: 1px solid #242934; }"
            "QFrame#segWell { background: #111317; border: 1px solid #242934; border-radius: 8px; }"
            "QFrame#receiptCard { background: #181C24; border: 1px solid #2C3240; border-radius: 10px; }"
            "QLabel { background: transparent; border: none; }"
            "QLineEdit, QComboBox { "
            "  background: #111317; color: #F4F4F5; border: 1px solid #2A303C; border-radius: 7px; "
            "  padding: 6px 10px; min-height: 22px; font-size: 13px; }"
            "QLineEdit:focus, QComboBox:focus { border: 1px solid #F59E0B; }"
            "QComboBox::drop-down { border: none; width: 22px; }"
            "QComboBox QAbstractItemView { background: #181B22; color: #F4F4F5; border: 1px solid #2A303C; "
            "  selection-background-color: #252A36; selection-color: #F59E0B; }"
            "QCheckBox { color: #94A3B8; font-size: 12px; spacing: 8px; }"
            "QCheckBox::indicator { width: 15px; height: 15px; border-radius: 4px; border: 1px solid #3A4150; background: #111317; }"
            "QCheckBox::indicator:checked { background: #F59E0B; border-color: #F59E0B; }"
            "QPushButton { "
            "  background: #F59E0B; color: #111317; border: none; border-radius: 7px; "
            "  padding: 8px 14px; font-size: 12px; font-weight: 700; }"
            "QPushButton:hover { background: #FBBF24; }"
            "QPushButton:pressed { background: #D97706; }"
            "QPushButton#secondaryBtn { "
            "  background: #1E222B; color: #E2E8F0; border: 1px solid #2E3442; font-weight: 600; }"
            "QPushButton#secondaryBtn:hover { background: #262B36; border-color: #3E4658; }"
            "QPushButton#quietBtn { "
            "  background: transparent; color: #94A3B8; border: 1px solid #242934; font-weight: 500; padding: 6px 10px; }"
            "QPushButton#quietBtn:hover { color: #F4F4F5; background: #1E222B; }"
            "QPushButton#dangerQuietBtn { "
            "  background: transparent; color: #F87171; border: 1px solid #3B2327; font-weight: 500; padding: 6px 10px; }"
            "QPushButton#dangerQuietBtn:hover { background: rgba(239,68,68,0.12); }"
            "QPushButton#navBtn { "
            "  background: transparent; color: #8B95A5; border: none; border-radius: 7px; "
            "  text-align: left; padding: 8px 12px; font-size: 13px; font-weight: 500; }"
            "QPushButton#navBtn:hover { background: #1D212A; color: #F4F4F5; }"
            "QPushButton#navBtn:checked { background: #232833; color: #F59E0B; font-weight: 600; }"
            "QPushButton#segBtn { "
            "  background: transparent; color: #71717A; border: none; border-radius: 6px; "
            "  padding: 6px 10px; font-size: 12px; font-weight: 600; }"
            "QPushButton#segBtn:hover { color: #E2E8F0; }"
            "QPushButton#segBtn:checked { background: #242934; color: #F4F4F5; }"
            "QPushButton#chipBtn { "
            "  background: transparent; color: #8B95A5; border: 1px solid transparent; border-radius: 6px; "
            "  padding: 5px 10px; font-size: 12px; font-weight: 500; }"
            "QPushButton#chipBtn:hover { color: #F4F4F5; background: #181B22; }"
            "QPushButton#chipBtn:checked { background: #232833; color: #F59E0B; border-color: #353C4B; font-weight: 600; }"
            "QTableWidget { background: transparent; color: #E2E8F0; border: none; font-size: 12px; "
            "  selection-background-color: #232833; selection-color: #F4F4F5; }"
            "QTableWidget::item { padding: 6px 8px; border-bottom: 1px solid #1E222B; color: #E2E8F0; }"
            "QHeaderView::section { background: transparent; color: #71717A; padding: 8px; "
            "  font-size: 11px; font-weight: 600; border: none; border-bottom: 1px solid #242934; }"
            "QScrollArea { background: transparent; border: none; }");
    }

    void buildUi() {
        auto* root = new QWidget();
        setCentralWidget(root);
        auto* shell = new QHBoxLayout(root);
        shell->setContentsMargins(0, 0, 0, 0);
        shell->setSpacing(0);

        // ---------------- LEFT SIDEBAR ----------------
        auto* sidebar = new QFrame();
        sidebar->setObjectName("sidebar");
        sidebar->setFixedWidth(220);
        auto* sbLay = new QVBoxLayout(sidebar);
        sbLay->setContentsMargins(16, 20, 16, 16);
        sbLay->setSpacing(4);

        auto* brandRow = new QHBoxLayout();
        brandRow->setSpacing(8);
        auto* beacon = new LiveBeaconDot(QColor("#22C55E"));
        auto* bTitle = new QLabel("Parking Gate");
        bTitle->setStyleSheet("color: #F4F4F5; font-size: 15px; font-weight: 600;");
        brandRow->addWidget(beacon);
        brandRow->addWidget(bTitle);
        brandRow->addStretch();
        sbLay->addLayout(brandRow);

        auto* bSub = new QLabel("RTU · C++20 DSA");
        bSub->setStyleSheet("color: #64748B; font-size: 11px; padding-left: 24px;");
        sbLay->addWidget(bSub);
        sbLay->addSpacing(18);

        navGroup_ = new QButtonGroup(this);
        const char* navLabels[] = {
            "Parking Lot",
            "Waiting Queue",
            "Activity Log",
            "Search && Sort",
            "Manage Slots"
        };
        for (int i = 0; i < 5; ++i) {
            auto* nb = new QPushButton(navLabels[i]);
            nb->setObjectName("navBtn");
            nb->setCheckable(true);
            nb->setCursor(Qt::PointingHandCursor);
            if (i == 0) nb->setChecked(true);
            navGroup_->addButton(nb, i);
            sbLay->addWidget(nb);
        }

        sbLay->addStretch();

        auto* btnDemo = new QPushButton("Load Demo Data");
        btnDemo->setObjectName("secondaryBtn");
        btnDemo->setCursor(Qt::PointingHandCursor);
        sbLay->addWidget(btnDemo);

        auto* fileRow = new QHBoxLayout();
        fileRow->setSpacing(6);
        auto* btnSave = new QPushButton("Save");
        btnSave->setObjectName("quietBtn");
        auto* btnLoad = new QPushButton("Load");
        btnLoad->setObjectName("quietBtn");
        auto* btnReset = new QPushButton("Reset");
        btnReset->setObjectName("dangerQuietBtn");
        fileRow->addWidget(btnSave);
        fileRow->addWidget(btnLoad);
        fileRow->addWidget(btnReset);
        sbLay->addLayout(fileRow);

        shell->addWidget(sidebar);

        // ---------------- RIGHT WORKSPACE ----------------
        auto* rightCol = new QWidget();
        auto* rightLay = new QVBoxLayout(rightCol);
        rightLay->setContentsMargins(0, 0, 0, 0);
        rightLay->setSpacing(0);

        // Top Header with Animated Gate Barrier & Rolling Telemetry
        auto* topHeader = new QFrame();
        topHeader->setObjectName("topHeader");
        auto* thLay = new QHBoxLayout(topHeader);
        thLay->setContentsMargins(24, 12, 24, 12);
        thLay->setSpacing(16);

        pageTitleLbl_ = new QLabel("Parking Lot");
        pageTitleLbl_->setStyleSheet("color: #F4F4F5; font-size: 16px; font-weight: 600;");
        thLay->addWidget(pageTitleLbl_);

        cmdInput_ = new QLineEdit();
        cmdInput_->setMaximumWidth(320);
        cmdInput_->setFont(monoFont(10, false));
        cmdInput_->setPlaceholderText("Command (Ctrl+K): park, exit, find, sort, undo");
        thLay->addWidget(cmdInput_, 1);

        auto* cmdShortcut = new QShortcut(QKeySequence("Ctrl+K"), this);
        connect(cmdShortcut, &QShortcut::activated, [this]() {
            cmdInput_->setFocus();
            cmdInput_->selectAll();
        });

        barrierWidget_ = new GateBarrierWidget();
        thLay->addWidget(barrierWidget_);

        auto addMetric = [&](const QString& cap, RollingNumberLabel*& val, const QString& prefix, const QString& color) {
            auto* col = new QVBoxLayout();
            col->setSpacing(0);
            auto* c = new QLabel(cap);
            c->setStyleSheet("color: #64748B; font-size: 10px; font-weight: 600;");
            val = new RollingNumberLabel(prefix, "");
            val->setFont(monoFont(11, true));
            val->setStyleSheet(QString("color: %1;").arg(color));
            col->addWidget(c);
            col->addWidget(val);
            thLay->addLayout(col);
        };
        addMetric("Free", statFreeLbl_, "", "#22C55E");
        addMetric("Parked", statOccLbl_, "", "#38BDF8");
        addMetric("Queue", statQueueLbl_, "", "#F59E0B");
        addMetric("Revenue", statRevLbl_, "Rs ", "#F4F4F5");
        rightLay->addWidget(topHeader);

        // Animated Toast Bar
        toastBar_ = new QFrame();
        toastBar_->setObjectName("toastBar");
        toastBar_->setVisible(false);
        toastOpacity_ = new QGraphicsOpacityEffect(toastBar_);
        toastBar_->setGraphicsEffect(toastOpacity_);
        auto* tLay = new QHBoxLayout(toastBar_);
        tLay->setContentsMargins(24, 8, 24, 8);
        toastLbl_ = new QLabel("");
        toastUndoBtn_ = new QPushButton("Undo");
        toastUndoBtn_->setObjectName("secondaryBtn");
        toastUndoBtn_->setVisible(false);
        auto* tClose = new QPushButton("Dismiss");
        tClose->setObjectName("quietBtn");
        tLay->addWidget(toastLbl_, 1);
        tLay->addWidget(toastUndoBtn_);
        tLay->addWidget(tClose);
        rightLay->addWidget(toastBar_);

        toastTimer_ = new QTimer(this);
        toastTimer_->setSingleShot(true);
        connect(toastTimer_, &QTimer::timeout, [this]() { toastBar_->setVisible(false); });
        connect(toastUndoBtn_, &QPushButton::clicked, [this]() { executeCommand("undo"); });
        connect(tClose, &QPushButton::clicked, [this]() { toastBar_->setVisible(false); });

        pageStack_ = new QStackedWidget();
        pageStack_->addWidget(buildLotPage());
        pageStack_->addWidget(buildQueuePage());
        pageStack_->addWidget(buildStackPage());
        pageStack_->addWidget(buildSearchSortPage());
        pageStack_->addWidget(buildSlotManagerPage());
        rightLay->addWidget(pageStack_, 1);

        shell->addWidget(rightCol, 1);

        // Signals
        connect(navGroup_, &QButtonGroup::idClicked, [this](int id) { switchPage(id, true); });
        connect(cmdInput_, &QLineEdit::returnPressed, [this]() {
            const std::string cmd = cmdInput_->text().trimmed().toStdString();
            cmdInput_->clear();
            if (!cmd.empty()) executeCommand(cmd);
        });
        connect(btnDemo, &QPushButton::clicked, [this]() { executeCommand("demo"); });
        connect(btnSave, &QPushButton::clicked, [this]() { executeCommand("save"); });
        connect(btnLoad, &QPushButton::clicked, [this]() { executeCommand("load"); });
        connect(btnReset, &QPushButton::clicked, [this]() {
            if (QMessageBox::question(this, "Reset Lot",
                    "Reset all bays, queues, stack logs, and receipts?",
                    QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes) {
                executeCommand("reset");
            }
        });
    }

    QWidget* buildLotPage() {
        auto* page = new QWidget();
        auto* lay = new QHBoxLayout(page);
        lay->setContentsMargins(0, 0, 0, 0);
        lay->setSpacing(0);

        auto* leftWrap = new QWidget();
        auto* leftLay = new QVBoxLayout(leftWrap);
        leftLay->setContentsMargins(24, 16, 24, 16);
        leftLay->setSpacing(12);

        auto* bar = new QHBoxLayout();
        bar->setSpacing(4);
        filterChips_ = new QButtonGroup(this);
        const char* chips[] = {"All", "Free", "Occupied", "2W", "4W"};
        for (int i = 0; i < 5; ++i) {
            auto* b = new QPushButton(chips[i]);
            b->setObjectName("chipBtn");
            b->setCheckable(true);
            if (i == 0) b->setChecked(true);
            filterChips_->addButton(b, i);
            bar->addWidget(b);
        }
        bar->addStretch();

        viewToggle_ = new QButtonGroup(this);
        auto* bMap = new QPushButton("Map");
        auto* bList = new QPushButton("List");
        for (int i = 0; i < 2; ++i) {
            auto* b = (i == 0) ? bMap : bList;
            b->setObjectName("chipBtn");
            b->setCheckable(true);
            if (i == 0) b->setChecked(true);
            viewToggle_->addButton(b, i);
            bar->addWidget(b);
        }
        leftLay->addLayout(bar);

        lotContentStack_ = new QStackedWidget();

        auto* scroll = new QScrollArea();
        scroll->setWidgetResizable(true);
        auto* host = new QWidget();
        auto* hLay = new QVBoxLayout(host);
        hLay->setContentsMargins(0, 4, 4, 0);
        hLay->setSpacing(12);

        zone2WHdr_ = new QLabel("Two-wheeler bays");
        zone2WHdr_->setStyleSheet("color: #8B95A5; font-size: 12px; font-weight: 600;");
        zone2WWrap_ = new QWidget();
        zone2WGrid_ = new QGridLayout(zone2WWrap_);
        zone2WGrid_->setContentsMargins(0, 0, 0, 0);
        zone2WGrid_->setSpacing(10);

        zone4WHdr_ = new QLabel("Four-wheeler bays");
        zone4WHdr_->setStyleSheet("color: #8B95A5; font-size: 12px; font-weight: 600;");
        zone4WWrap_ = new QWidget();
        zone4WGrid_ = new QGridLayout(zone4WWrap_);
        zone4WGrid_->setContentsMargins(0, 0, 0, 0);
        zone4WGrid_->setSpacing(10);

        lotEmptyFilterLbl_ = new QLabel("No bays match the selected filter.");
        lotEmptyFilterLbl_->setAlignment(Qt::AlignCenter);
        lotEmptyFilterLbl_->setVisible(false);
        lotEmptyFilterLbl_->setStyleSheet("color: #71717A; font-size: 13px; padding: 48px 0;");

        hLay->addWidget(zone2WHdr_);
        hLay->addWidget(zone2WWrap_);
        hLay->addWidget(zone4WHdr_);
        hLay->addWidget(zone4WWrap_);
        hLay->addWidget(lotEmptyFilterLbl_);
        hLay->addStretch();
        scroll->setWidget(host);
        lotContentStack_->addWidget(scroll);

        lotTable_ = new QTableWidget(0, 7);
        styleCleanTable(lotTable_);
        lotTable_->setHorizontalHeaderLabels(
            {"Slot", "Type", "Status", "Session", "Plate", "Driver", "Entry Time"});
        {
            auto* h = lotTable_->horizontalHeader();
            h->setSectionResizeMode(0, QHeaderView::ResizeToContents);
            h->setSectionResizeMode(1, QHeaderView::ResizeToContents);
            h->setSectionResizeMode(2, QHeaderView::ResizeToContents);
            h->setSectionResizeMode(3, QHeaderView::ResizeToContents);
            h->setSectionResizeMode(4, QHeaderView::ResizeToContents);
            h->setSectionResizeMode(5, QHeaderView::Stretch);
            h->setSectionResizeMode(6, QHeaderView::Stretch);
        }
        lotContentStack_->addWidget(lotTable_);
        leftLay->addWidget(lotContentStack_, 1);
        lay->addWidget(leftWrap, 1);

        // Right Gate Panel
        auto* gatePanel = new QFrame();
        gatePanel->setObjectName("gatePanel");
        gatePanel->setFixedWidth(324);
        auto* gLay = new QVBoxLayout(gatePanel);
        gLay->setContentsMargins(20, 16, 20, 16);
        gLay->setSpacing(14);

        auto* seg = new QFrame();
        seg->setObjectName("segWell");
        auto* sLay = new QHBoxLayout(seg);
        sLay->setContentsMargins(3, 3, 3, 3);
        sLay->setSpacing(3);
        gateModeGroup_ = new QButtonGroup(this);
        gateModeEntryBtn_ = new QPushButton("Entry");
        gateModeExitBtn_ = new QPushButton("Checkout");
        for (int i = 0; i < 2; ++i) {
            auto* b = (i == 0) ? gateModeEntryBtn_ : gateModeExitBtn_;
            b->setObjectName("segBtn");
            b->setCheckable(true);
            if (i == 0) b->setChecked(true);
            gateModeGroup_->addButton(b, i);
            sLay->addWidget(b);
        }
        gLay->addWidget(seg);

        gateStack_ = new QStackedWidget();
        gLay->addWidget(gateStack_, 1);

        // Gate 0: Entry
        auto* pgEntry = new QWidget();
        auto* eLay = new QVBoxLayout(pgEntry);
        eLay->setContentsMargins(0, 2, 0, 0);
        eLay->setSpacing(10);
        entryContextLbl_ = new QLabel("Vehicle entry");
        entryContextLbl_->setStyleSheet("color: #F4F4F5; font-size: 14px; font-weight: 600;");
        eLay->addWidget(entryContextLbl_);
        eLay->addWidget(makeFieldLabel("Vehicle plate"));
        entryPlate_ = new QLineEdit();
        entryPlate_->setFont(monoFont(11, false));
        entryPlate_->setPlaceholderText("RJ14AB1234");
        eLay->addWidget(entryPlate_);
        eLay->addWidget(makeFieldLabel("Driver name"));
        entryOwner_ = new QLineEdit();
        entryOwner_->setPlaceholderText("Aarav Sharma");
        eLay->addWidget(entryOwner_);
        eLay->addWidget(makeFieldLabel("Category"));
        entryType_ = new QComboBox();
        entryType_->addItems({"2-Wheeler (2W)", "4-Wheeler (4W)"});
        eLay->addWidget(entryType_);
        entryAutoQ_ = new QCheckBox("Join waiting queue if full");
        entryAutoQ_->setChecked(true);
        eLay->addWidget(entryAutoQ_);
        entryErrLbl_ = makeErrLabel();
        eLay->addWidget(entryErrLbl_);
        btnPark_ = new QPushButton("Open Gate & Park");
        btnPark_->setMinimumHeight(36);
        eLay->addWidget(btnPark_);
        eLay->addStretch();

        // Gate 1: Thermal Receipt Checkout
        auto* pgExit = new QWidget();
        auto* xLay = new QVBoxLayout(pgExit);
        xLay->setContentsMargins(0, 2, 0, 0);
        xLay->setSpacing(10);
        xLay->addWidget(makeFieldLabel("Parked plate"));
        exitPlate_ = new QLineEdit();
        exitPlate_->setFont(monoFont(11, false));
        exitPlate_->setPlaceholderText("RJ14AB1234");
        xLay->addWidget(exitPlate_);
        xLay->addWidget(makeFieldLabel("Duration"));
        exitHoursCombo_ = new QComboBox();
        exitHoursCombo_->setEditable(true);
        exitHoursCombo_->addItems({"Live clock", "1 hr", "2 hrs", "3 hrs", "5 hrs", "8 hrs"});
        xLay->addWidget(exitHoursCombo_);

        receiptCard_ = new ThermalReceiptCard();
        xLay->addWidget(receiptCard_);

        exitErrLbl_ = makeErrLabel();
        xLay->addWidget(exitErrLbl_);
        auto* btnCheckout = new QPushButton("Complete Checkout");
        btnCheckout->setMinimumHeight(36);
        xLay->addWidget(btnCheckout);
        xLay->addStretch();

        // Gate 2: Maintenance Hold
        auto* pgMaint = new QWidget();
        auto* mLay = new QVBoxLayout(pgMaint);
        mLay->setContentsMargins(0, 2, 0, 0);
        mLay->setSpacing(10);
        maintSlotLbl_ = new QLabel("Slot S-03 · Maintenance");
        maintSlotLbl_->setStyleSheet("color: #F4F4F5; font-size: 14px; font-weight: 600;");
        maintRestoreBtn_ = new QPushButton("Restore Bay to Free");
        maintRestoreBtn_->setMinimumHeight(36);
        mLay->addWidget(maintSlotLbl_);
        mLay->addWidget(maintRestoreBtn_);
        mLay->addStretch();

        gateStack_->addWidget(pgEntry);
        gateStack_->addWidget(pgExit);
        gateStack_->addWidget(pgMaint);

        lay->addWidget(gatePanel);

        // Signals
        connect(filterChips_, &QButtonGroup::idClicked, [this](int id) {
            lotFilter_ = id;
            refreshLot();
        });
        connect(viewToggle_, &QButtonGroup::idClicked, [this](int id) {
            lotContentStack_->setCurrentIndex(id);
        });
        connect(lotTable_, &QTableWidget::cellClicked, [this](int row, int) {
            if (auto* it = lotTable_->item(row, 0)) selectSlot(it->text().toStdString());
        });
        connect(gateModeGroup_, &QButtonGroup::idClicked, [this](int id) {
            switchGatePage(id);
            if (id == 0) {
                selectedSlotId_.clear();
                entryContextLbl_->setText("Vehicle entry");
                refreshLot();
            } else {
                updateCheckoutPreview();
            }
        });
        connect(btnPark_, &QPushButton::clicked, [this]() {
            entryErrLbl_->setVisible(false);
            const auto vt = (entryType_->currentIndex() == 0)
                                ? pms::VehicleType::TwoWheeler
                                : pms::VehicleType::FourWheeler;
            const auto res = sys_.enterVehicle(
                entryPlate_->text().toStdString(),
                entryOwner_->text().toStdString(),
                vt,
                entryAutoQ_->isChecked());
            if (res.outcome == pms::EntryResult::Outcome::Parked ||
                res.outcome == pms::EntryResult::Outcome::Waitlisted) {
                entryPlate_->clear();
                entryOwner_->clear();
                selectedSlotId_.clear();
                pulseSlotId_ = res.slotId;
                barrierWidget_->triggerBarrierOpen();
                refreshAll(true);
                showToast(toQ(res.message), "success", true);
            } else {
                entryErrLbl_->setText(toQ(res.message));
                entryErrLbl_->setVisible(true);
            }
        });
        connect(entryOwner_, &QLineEdit::returnPressed, btnPark_, &QPushButton::click);
        connect(exitPlate_, &QLineEdit::returnPressed, btnCheckout, &QPushButton::click);
        connect(exitPlate_, &QLineEdit::textChanged, [this](const QString&) { updateCheckoutPreview(); });
        connect(exitHoursCombo_, &QComboBox::currentTextChanged, [this](const QString&) { updateCheckoutPreview(); });
        connect(btnCheckout, &QPushButton::clicked, [this]() {
            exitErrLbl_->setVisible(false);
            const std::string plate = exitPlate_->text().toStdString();
            const double hrs = parseHoursText(exitHoursCombo_->currentText());
            std::time_t overrideTs = 0;
            if (hrs > 0.0) {
                const auto lkp = sys_.searchVehicle(plate);
                if (lkp.foundActive) {
                    overrideTs = lkp.activeRecord.entryTime + static_cast<std::time_t>(hrs * 3600.0);
                }
            }
            const auto res = sys_.exitVehicle(plate, overrideTs);
            if (!res.success) {
                exitErrLbl_->setText(toQ(res.message));
                exitErrLbl_->setVisible(true);
                return;
            }
            exitPlate_->clear();
            selectedSlotId_.clear();
            pulseSlotId_ = res.receipt.slotId;
            barrierWidget_->triggerBarrierOpen();
            refreshAll(true);
            showToast(toQ(res.message), "success");
        });
        connect(maintRestoreBtn_, &QPushButton::clicked, [this]() {
            if (!selectedSlotId_.empty()) {
                std::string msg;
                if (sys_.setSlotMaintenance(selectedSlotId_, false, msg)) {
                    pulseSlotId_ = selectedSlotId_;
                    selectedSlotId_.clear();
                    gateModeEntryBtn_->setChecked(true);
                    switchGatePage(0);
                    refreshAll(true);
                    showToast(toQ(msg), "info");
                }
            }
        });

        return page;
    }

    QWidget* buildQueuePage() {
        auto* page = new QWidget();
        auto* lay = new QVBoxLayout(page);
        lay->setContentsMargins(24, 20, 24, 20);
        lay->setSpacing(14);

        auto* split = new QHBoxLayout();
        split->setSpacing(20);
        auto makeLane = [&](const QString& title, const QString& desc, QStackedWidget*& st, QTableWidget*& tbl) {
            auto* col = new QVBoxLayout();
            col->setSpacing(8);
            auto* hdrRow = new QHBoxLayout();
            auto* dot = new LiveBeaconDot(QColor("#F59E0B"));
            auto* h = new QLabel(title);
            h->setStyleSheet("color: #F4F4F5; font-size: 13px; font-weight: 600;");
            hdrRow->addWidget(dot);
            hdrRow->addWidget(h);
            hdrRow->addStretch();
            col->addLayout(hdrRow);

            st = new QStackedWidget();
            tbl = new QTableWidget(0, 4);
            styleCleanTable(tbl);
            tbl->setHorizontalHeaderLabels({"Pos", "Plate", "Driver", "Since"});
            tbl->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
            tbl->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
            tbl->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
            tbl->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
            st->addWidget(tbl);
            st->addWidget(makeQuietEmpty("No vehicles waiting", desc));
            col->addWidget(st, 1);
            return col;
        };
        split->addLayout(makeLane("Two-wheeler queue (FIFO)",
            "Incoming 2W vehicles queue here when all 2W bays are full.", q2Stack_, q2Table_));
        split->addLayout(makeLane("Four-wheeler queue (FIFO)",
            "Incoming 4W vehicles queue here when all 4W bays are full.", q4Stack_, q4Table_));
        lay->addLayout(split, 1);

        auto* bar = new QHBoxLayout();
        bar->setSpacing(8);
        qCancelInput_ = new QLineEdit();
        qCancelInput_->setFont(monoFont(11, false));
        qCancelInput_->setPlaceholderText("Plate to remove from queue");
        auto* btnRemQ = new QPushButton("Remove from Queue");
        btnRemQ->setObjectName("dangerQuietBtn");
        bar->addWidget(qCancelInput_, 1);
        bar->addWidget(btnRemQ);
        lay->addLayout(bar);

        connect(q2Table_, &QTableWidget::cellClicked, [this](int r, int) {
            if (auto* it = q2Table_->item(r, 1)) qCancelInput_->setText(it->text());
        });
        connect(q4Table_, &QTableWidget::cellClicked, [this](int r, int) {
            if (auto* it = q4Table_->item(r, 1)) qCancelInput_->setText(it->text());
        });
        connect(btnRemQ, &QPushButton::clicked, [this]() {
            if (sys_.cancelWaitingVehicle(qCancelInput_->text().toStdString())) {
                qCancelInput_->clear();
                refreshAll(false);
                showToast("Removed from waiting queue.", "info");
            } else {
                showToast("Vehicle not found in queue.", "error");
            }
        });
        return page;
    }

    QWidget* buildStackPage() {
        auto* page = new QWidget();
        auto* lay = new QVBoxLayout(page);
        lay->setContentsMargins(24, 20, 24, 20);
        lay->setSpacing(12);

        auto* top = new QHBoxLayout();
        auto* sub = new QLabel("LIFO Stack — newest action at top");
        sub->setStyleSheet("color: #8B95A5; font-size: 12px;");
        auto* btnUndo = new QPushButton("Undo Last Entry");
        btnUndo->setObjectName("secondaryBtn");
        top->addWidget(sub, 1);
        top->addWidget(btnUndo);
        lay->addLayout(top);

        stackPageContent_ = new QStackedWidget();
        stackTable_ = new QTableWidget(0, 5);
        styleCleanTable(stackTable_);
        stackTable_->setHorizontalHeaderLabels({"Pos", "Action", "Plate", "Target", "Details"});
        stackTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
        stackTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
        stackTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
        stackTable_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
        stackTable_->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
        stackPageContent_->addWidget(stackTable_);
        stackPageContent_->addWidget(makeQuietEmpty("No activity yet",
            "Gate operations appear here with the newest entry at top."));
        lay->addWidget(stackPageContent_, 1);

        connect(btnUndo, &QPushButton::clicked, [this]() { executeCommand("undo"); });
        return page;
    }

    QWidget* buildSearchSortPage() {
        auto* page = new QWidget();
        auto* lay = new QVBoxLayout(page);
        lay->setContentsMargins(24, 20, 24, 20);
        lay->setSpacing(12);

        auto* sRow = new QHBoxLayout();
        sRow->setSpacing(8);
        searchMode_ = new QComboBox();
        searchMode_->addItems({
            "Vehicle plate (Binary Search)",
            "Slot ID (Linear Search)",
            "Session ID (Binary Search)"
        });
        searchQuery_ = new QLineEdit();
        searchQuery_->setFont(monoFont(11, false));
        searchQuery_->setPlaceholderText("RJ14AB1234, S-01, or 101");
        auto* btnSearch = new QPushButton("Search");
        sRow->addWidget(searchMode_, 2);
        sRow->addWidget(searchQuery_, 2);
        sRow->addWidget(btnSearch);
        lay->addLayout(sRow);

        searchResultLbl_ = new QLabel("Run a query to inspect matches and comparisons.");
        searchResultLbl_->setWordWrap(true);
        searchResultLbl_->setFont(monoFont(10, false));
        searchResultLbl_->setStyleSheet("color: #94A3B8; padding: 8px 0; border-bottom: 1px solid #242934;");
        lay->addWidget(searchResultLbl_);

        auto* rRow = new QHBoxLayout();
        rRow->setSpacing(8);
        sortMode_ = new QComboBox();
        sortMode_->addItems({
            "Active vehicles — Quick Sort by plate",
            "Active vehicles — Quick Sort by entry time",
            "Active vehicles — Quick Sort by slot ID",
            "Completed receipts — Merge Sort by fee",
            "Completed receipts — Merge Sort by plate",
            "Completed receipts — Linked List Merge Sort"
        });
        sortMetricsLbl_ = new QLabel("");
        sortMetricsLbl_->setFont(monoFont(10, false));
        sortMetricsLbl_->setStyleSheet("color: #F59E0B;");
        rRow->addWidget(sortMode_, 1);
        rRow->addWidget(sortMetricsLbl_);
        lay->addLayout(rRow);

        sortContent_ = new QStackedWidget();
        sortTable_ = new QTableWidget(0, 6);
        styleCleanTable(sortTable_);
        sortTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        sortContent_->addWidget(sortTable_);
        sortContent_->addWidget(makeQuietEmpty("No records to sort",
            "Park or exit vehicles first to sort active bays or billing receipts."));
        lay->addWidget(sortContent_, 1);

        connect(btnSearch, &QPushButton::clicked, [this]() { runSearch(); });
        connect(searchQuery_, &QLineEdit::returnPressed, [this]() { runSearch(); });
        connect(sortMode_, QOverload<int>::of(&QComboBox::currentIndexChanged), [this](int) { refreshSort(); });
        return page;
    }

    QWidget* buildSlotManagerPage() {
        auto* page = new QWidget();
        auto* lay = new QVBoxLayout(page);
        lay->setContentsMargins(24, 20, 24, 20);
        lay->setSpacing(12);

        auto* row = new QHBoxLayout();
        row->setSpacing(8);
        adminSlotInput_ = new QLineEdit();
        adminSlotInput_->setFont(monoFont(11, false));
        adminSlotInput_->setPlaceholderText("Slot ID (e.g. S-07)");
        adminTypeInput_ = new QComboBox();
        adminTypeInput_->addItems({"2W", "4W"});
        auto* btnAdd = new QPushButton("Add Slot");
        auto* btnMaint = new QPushButton("Toggle Maint.");
        btnMaint->setObjectName("secondaryBtn");
        auto* btnRem = new QPushButton("Remove");
        btnRem->setObjectName("dangerQuietBtn");
        row->addWidget(adminSlotInput_, 2);
        row->addWidget(adminTypeInput_, 1);
        row->addWidget(btnAdd);
        row->addWidget(btnMaint);
        row->addWidget(btnRem);
        lay->addLayout(row);

        adminErrLbl_ = makeErrLabel();
        lay->addWidget(adminErrLbl_);

        adminTable_ = new QTableWidget(0, 5);
        styleCleanTable(adminTable_);
        adminTable_->setHorizontalHeaderLabels({"Node", "Slot ID", "Type", "Status", "Occupant"});
        adminTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        lay->addWidget(adminTable_, 1);

        connect(adminSlotInput_, &QLineEdit::returnPressed, btnAdd, &QPushButton::click);
        connect(adminTable_, &QTableWidget::cellClicked, [this](int r, int) {
            if (auto* it = adminTable_->item(r, 1)) adminSlotInput_->setText(it->text());
        });
        connect(btnAdd, &QPushButton::clicked, [this]() {
            adminErrLbl_->setVisible(false);
            const auto vt = (adminTypeInput_->currentIndex() == 0)
                                ? pms::VehicleType::TwoWheeler
                                : pms::VehicleType::FourWheeler;
            std::string msg;
            if (sys_.addSlot(adminSlotInput_->text().toStdString(), vt, msg)) {
                pulseSlotId_ = pms::normalizePlate(adminSlotInput_->text().toStdString());
                adminSlotInput_->clear();
                refreshAll(true);
                showToast(toQ(msg), "success");
            } else {
                adminErrLbl_->setText(toQ(msg));
                adminErrLbl_->setVisible(true);
            }
        });
        connect(btnMaint, &QPushButton::clicked, [this]() {
            adminErrLbl_->setVisible(false);
            const std::string sid = adminSlotInput_->text().toStdString();
            const pms::SlotNode* n = sys_.searchSlotById(sid);
            if (n == nullptr) {
                adminErrLbl_->setText("Enter or click an existing Slot ID.");
                adminErrLbl_->setVisible(true);
                return;
            }
            std::string msg;
            if (sys_.setSlotMaintenance(sid, n->status == pms::SlotStatus::Free, msg)) {
                pulseSlotId_ = n->slotId;
                refreshAll(true);
                showToast(toQ(msg), "info");
            } else {
                adminErrLbl_->setText(toQ(msg));
                adminErrLbl_->setVisible(true);
            }
        });
        connect(btnRem, &QPushButton::clicked, [this]() {
            adminErrLbl_->setVisible(false);
            const std::string sid = adminSlotInput_->text().toStdString();
            std::string msg;
            if (sys_.removeSlot(sid, msg)) {
                if (selectedSlotId_ == pms::normalizePlate(sid)) selectedSlotId_.clear();
                adminSlotInput_->clear();
                refreshAll(false);
                showToast(toQ(msg), "info");
            } else {
                adminErrLbl_->setText(toQ(msg));
                adminErrLbl_->setVisible(true);
            }
        });
        return page;
    }

    static QLabel* makeFieldLabel(const QString& text) {
        auto* l = new QLabel(text);
        l->setStyleSheet("color: #8B95A5; font-size: 12px; font-weight: 500;");
        return l;
    }

    static QLabel* makeErrLabel() {
        auto* l = new QLabel("");
        l->setWordWrap(true);
        l->setVisible(false);
        l->setStyleSheet("color: #F87171; font-size: 11px; font-weight: 600;");
        return l;
    }

    void switchPage(int id, bool animate) {
        if (id < 0 || id >= pageStack_->count()) return;
        if (auto* b = navGroup_->button(id)) b->setChecked(true);
        pageStack_->setCurrentIndex(id);
        static const char* titles[] = {
            "Parking Lot",
            "Waiting Queue",
            "Activity Log",
            "Search & Sort",
            "Manage Slots"
        };
        pageTitleLbl_->setText(titles[id]);
        if (animate) {
            animateSlideIn(pageStack_->widget(id));
        }
    }

    void switchGatePage(int id, bool animate = true) {
        if (id < 0 || id >= gateStack_->count()) return;
        gateStack_->setCurrentIndex(id);
        if (animate) {
            animateSlideIn(gateStack_->widget(id));
        }
    }

    void showToast(const QString& msg, const QString& kind, bool allowUndo = false) {
        QString fg = "#E2E8F0";
        if (kind == "success") fg = "#22C55E";
        else if (kind == "error") fg = "#EF4444";
        toastBar_->setStyleSheet("QFrame#toastBar { background: #181B22; border-bottom: 1px solid #242934; }");
        toastLbl_->setStyleSheet(QString("color: %1; font-size: 12px; font-weight: 600;").arg(fg));
        toastLbl_->setText(msg);
        toastUndoBtn_->setVisible(allowUndo);
        toastBar_->setVisible(true);
        animateOpacityReveal(toastBar_, toastOpacity_);
        toastTimer_->start(allowUndo ? 6000 : 4000);
    }

    void selectSlot(const std::string& slotId, bool animate = true) {
        selectedSlotId_ = slotId;
        const pms::SlotNode* n = sys_.searchSlotById(slotId);
        if (n == nullptr) {
            gateModeEntryBtn_->setChecked(true);
            switchGatePage(0, animate);
        } else if (n->status == pms::SlotStatus::Occupied) {
            gateModeExitBtn_->setChecked(true);
            exitPlate_->setText(toQ(n->parkedVehicle.vehicleNumber));
            updateCheckoutPreview();
            switchGatePage(1, animate);
        } else if (n->status == pms::SlotStatus::Unavailable) {
            maintSlotLbl_->setText(QString("Slot %1 · Unavailable").arg(toQ(n->slotId)));
            switchGatePage(2, animate);
        } else {
            gateModeEntryBtn_->setChecked(true);
            entryType_->setCurrentIndex(n->allowedType == pms::VehicleType::TwoWheeler ? 0 : 1);
            entryContextLbl_->setText(QString("Park in %1 (%2)").arg(
                toQ(n->slotId), toQ(pms::vehicleTypeToString(n->allowedType))));
            switchGatePage(0, animate);
            entryPlate_->setFocus();
        }
        refreshLot();
    }

    void updateCheckoutPreview() {
        exitErrLbl_->setVisible(false);
        const std::string plate = pms::normalizePlate(exitPlate_->text().toStdString());
        if (plate.empty()) {
            receiptCard_->setReceiptData("—", "Select an occupied bay or type a plate", "0 hr", "Rs 0");
            return;
        }
        const auto lkp = sys_.searchVehicle(plate);
        if (!lkp.foundActive) {
            receiptCard_->setReceiptData(toQ(plate), "No active session found", "—", "—");
            return;
        }
        const double hrs = parseHoursText(exitHoursCombo_->currentText());
        const std::time_t exitTs = (hrs > 0.0)
                                       ? lkp.activeRecord.entryTime + static_cast<std::time_t>(hrs * 3600.0)
                                       : std::time(nullptr);
        const auto [billed, fee] = pms::calculateParkingFee(
            lkp.activeRecord.type, lkp.activeRecord.entryTime, exitTs);
        receiptCard_->setReceiptData(
            toQ(lkp.activeRecord.vehicleNumber),
            QString("Bay %1 · #%2 · %3")
                .arg(toQ(lkp.activeRecord.slotId))
                .arg(lkp.activeRecord.sessionId)
                .arg(toQ(lkp.activeRecord.ownerName)),
            QString("%1 hr billed").arg(static_cast<int>(billed)),
            QString("Rs %1").arg(static_cast<int>(fee)));
    }

    void executeCommand(const std::string& raw) {
        const auto tokens = tokenizeWords(raw);
        if (tokens.empty()) return;
        const std::string cmd = toLowerCopy(tokens[0]);
        const std::string fullLower = toLowerCopy(raw);

        if (cmd == "demo" || fullLower == "load demo") {
            sys_.loadDemoScenario();
            selectedSlotId_.clear();
            pulseSlotId_ = "S-04";
            barrierWidget_->triggerBarrierOpen();
            refreshAll(true);
            showToast("Loaded sample demo lot.", "info");
            return;
        }
        if (cmd == "save") {
            showToast(sys_.saveToFile(kDataFile) ? "Saved to parking_data.txt." : "Save failed.",
                      sys_.saveToFile(kDataFile) ? "success" : "error");
            return;
        }
        if (cmd == "load") {
            if (sys_.loadFromFile(kDataFile)) {
                selectedSlotId_.clear();
                refreshAll(false);
                showToast("Loaded from parking_data.txt.", "success");
            } else {
                showToast("No saved parking_data.txt found.", "error");
            }
            return;
        }
        if (cmd == "reset") {
            selectedSlotId_.clear();
            sys_.resetToDefaultLot();
            refreshAll(false);
            showToast("Lot reset to clean 6-bay configuration.", "info");
            return;
        }
        if (cmd == "undo" || cmd == "pop") {
            const auto u = sys_.undoLastEntry();
            selectedSlotId_.clear();
            if (u.success) barrierWidget_->triggerBarrierOpen();
            refreshAll(u.success);
            showToast(toQ(u.message), u.success ? "info" : "error");
            return;
        }
        if (cmd == "lot" || cmd == "slots" || cmd == "map") { switchPage(0, true); return; }
        if (cmd == "queue" || cmd == "waiting") { switchPage(1, true); return; }
        if (cmd == "stack" || cmd == "history" || cmd == "log") { switchPage(2, true); return; }
        if (cmd == "manage") { switchPage(4, true); return; }
        if (cmd == "sort" || cmd == "reports") {
            switchPage(3, true);
            if (fullLower.find("fee") != std::string::npos) sortMode_->setCurrentIndex(3);
            else if (fullLower.find("linked") != std::string::npos) sortMode_->setCurrentIndex(5);
            else if (fullLower.find("time") != std::string::npos) sortMode_->setCurrentIndex(1);
            else if (fullLower.find("slot") != std::string::npos) sortMode_->setCurrentIndex(2);
            else sortMode_->setCurrentIndex(0);
            refreshSort();
            return;
        }
        if ((cmd == "add" && tokens.size() >= 3 && toLowerCopy(tokens[1]) == "slot")) {
            auto vt = pms::VehicleType::FourWheeler;
            if (tokens.size() >= 4 && toLowerCopy(tokens[3]).find('2') != std::string::npos) vt = pms::VehicleType::TwoWheeler;
            std::string msg;
            const bool ok = sys_.addSlot(tokens[2], vt, msg);
            if (ok) pulseSlotId_ = pms::normalizePlate(tokens[2]);
            refreshAll(ok);
            showToast(toQ(msg), ok ? "success" : "error");
            return;
        }
        if (cmd == "remove" && tokens.size() >= 3 && toLowerCopy(tokens[1]) == "slot") {
            std::string msg;
            const bool ok = sys_.removeSlot(tokens[2], msg);
            refreshAll(false);
            showToast(toQ(msg), ok ? "info" : "error");
            return;
        }
        if (cmd == "maint" && tokens.size() >= 2) {
            const auto* n = sys_.searchSlotById(tokens[1]);
            std::string msg = "Slot not found.";
            const bool ok = (n != nullptr) && sys_.setSlotMaintenance(tokens[1], n->status == pms::SlotStatus::Free, msg);
            if (ok) pulseSlotId_ = n->slotId;
            refreshAll(ok);
            showToast(toQ(msg), ok ? "info" : "error");
            return;
        }
        if (cmd == "park" && tokens.size() >= 2) {
            auto vt = pms::VehicleType::FourWheeler;
            std::string owner = "Driver";
            for (std::size_t i = 2; i < tokens.size(); ++i) {
                const auto t = toLowerCopy(tokens[i]);
                if (t == "2w" || t == "2") vt = pms::VehicleType::TwoWheeler;
                else if (t == "4w" || t == "4") vt = pms::VehicleType::FourWheeler;
                else owner = (owner == "Driver") ? tokens[i] : (owner + " " + tokens[i]);
            }
            const auto res = sys_.enterVehicle(tokens[1], owner, vt, true);
            const bool ok = (res.outcome == pms::EntryResult::Outcome::Parked ||
                             res.outcome == pms::EntryResult::Outcome::Waitlisted);
            if (ok) {
                pulseSlotId_ = res.slotId;
                barrierWidget_->triggerBarrierOpen();
            }
            refreshAll(ok);
            showToast(toQ(res.message), ok ? "success" : "error", ok);
            return;
        }
        if ((cmd == "exit" || cmd == "checkout") && tokens.size() >= 2) {
            double hrs = (tokens.size() >= 3) ? parseHoursText(toQ(tokens[2])) : 0.0;
            std::time_t overrideTs = 0;
            if (hrs > 0.0) {
                const auto lkp = sys_.searchVehicle(tokens[1]);
                if (lkp.foundActive) overrideTs = lkp.activeRecord.entryTime + static_cast<std::time_t>(hrs * 3600.0);
            }
            const auto res = sys_.exitVehicle(tokens[1], overrideTs);
            if (res.success) {
                pulseSlotId_ = res.receipt.slotId;
                barrierWidget_->triggerBarrierOpen();
            }
            refreshAll(res.success);
            showToast(toQ(res.message), res.success ? "success" : "error");
            return;
        }
        if (cmd == "find" && tokens.size() >= 2) {
            const auto lkp = sys_.searchVehicle(tokens[1]);
            if (lkp.foundActive) {
                pulseSlotId_ = lkp.activeRecord.slotId;
                selectSlot(lkp.activeRecord.slotId);
                switchPage(0, true);
                showToast(QString("Binary Search (%1 cmp): %2 in %3")
                              .arg(lkp.activeSearchStats.comparisons)
                              .arg(toQ(lkp.activeRecord.vehicleNumber), toQ(lkp.activeRecord.slotId)),
                          "info");
            } else {
                showToast("Vehicle not currently active.", "info");
            }
            return;
        }
        showToast("Unknown command. Try: demo, park <plate>, exit <plate>, find <plate>, sort fee, undo", "error");
    }

    void runSearch() {
        const std::string q = searchQuery_->text().toStdString();
        const int m = searchMode_->currentIndex();
        if (m == 0) {
            const auto r = sys_.searchVehicle(q);
            std::ostringstream oss;
            oss << "Binary Search (" << r.activeSearchStats.comparisons << " cmp) · ";
            if (r.foundActive) {
                oss << "Active: " << r.activeRecord.slotId << " · #" << r.activeRecord.sessionId
                    << " · " << r.activeRecord.ownerName;
            } else if (r.foundInQueue) {
                oss << "Waiting (" << pms::vehicleTypeToString(r.queueType) << "): #" << r.queuePosition;
            } else {
                oss << "Not parked or waiting";
            }
            oss << " · Past (Linear, " << r.pastComparisons << " checks): " << r.pastSessions.size();
            searchResultLbl_->setText(toQ(oss.str()));
        } else if (m == 1) {
            const auto* slot = sys_.searchSlotById(q);
            if (slot == nullptr) searchResultLbl_->setText("Linear Search · Slot not found.");
            else searchResultLbl_->setText(QString("Linear Search · %1 (%2) · %3")
                .arg(toQ(slot->slotId), toQ(pms::vehicleTypeToString(slot->allowedType)),
                     toQ(pms::slotStatusToString(slot->status))));
        } else {
            bool ok = false;
            const int sid = searchQuery_->text().toInt(&ok);
            if (!ok) {
                searchResultLbl_->setText("Enter a numeric Session ID (e.g. 101).");
                return;
            }
            pms::SessionRecord rec;
            const auto st = sys_.searchCompletedBySessionId(sid, rec);
            searchResultLbl_->setText(st.found
                ? QString("Binary Search (%1 cmp) · #%2 · %3 · %4 · Rs %5")
                      .arg(st.comparisons).arg(rec.sessionId)
                      .arg(toQ(rec.vehicleNumber), toQ(rec.slotId))
                      .arg(static_cast<int>(rec.feeAmount))
                : QString("Binary Search (%1 cmp) · Session #%2 not found.").arg(st.comparisons).arg(sid));
        }
    }

    void refreshAll(bool animateMetrics) {
        const auto s = sys_.getSummary();
        statFreeLbl_->setValue(static_cast<int>(s.freeSlots), animateMetrics);
        statOccLbl_->setValue(static_cast<int>(s.occupiedSlots), animateMetrics);
        statQueueLbl_->setValue(static_cast<int>(s.waiting2W + s.waiting4W), animateMetrics);
        statRevLbl_->setValue(static_cast<int>(s.totalRevenue), animateMetrics);

        const double ratio = (s.totalSlots > 0)
                                 ? static_cast<double>(s.occupiedSlots) / static_cast<double>(s.totalSlots)
                                 : 0.0;
        barrierWidget_->setOccupancy(ratio, animateMetrics);

        refreshLot();
        if (animateMetrics) pulseSlotId_.clear();
        refreshQueues();
        refreshStack();
        refreshSort();
        refreshAdmin();
        updateCheckoutPreview();
    }

    void refreshLot() {
        auto clearGrid = [](QGridLayout* g) {
            QLayoutItem* it = nullptr;
            while ((it = g->takeAt(0)) != nullptr) {
                if (QWidget* w = it->widget()) {
                    w->hide();
                    w->setParent(nullptr);
                    w->deleteLater();
                }
                delete it;
            }
        };
        clearGrid(zone2WGrid_);
        clearGrid(zone4WGrid_);
        lotTable_->setRowCount(0);

        const pms::SlotNode* curr = sys_.slots().head();
        int idx2 = 0, idx4 = 0;
        constexpr int kCols = 3;

        while (curr != nullptr) {
            bool match = true;
            if (lotFilter_ == 1 && curr->status != pms::SlotStatus::Free) match = false;
            else if (lotFilter_ == 2 && curr->status != pms::SlotStatus::Occupied) match = false;
            else if (lotFilter_ == 3 && curr->allowedType != pms::VehicleType::TwoWheeler) match = false;
            else if (lotFilter_ == 4 && curr->allowedType != pms::VehicleType::FourWheeler) match = false;

            if (match) {
                const std::string sid = curr->slotId;
                auto* tile = new ParkingBayTile(
                    curr->slotId,
                    curr->allowedType,
                    curr->status,
                    curr->parkedVehicle.vehicleNumber,
                    curr->parkedVehicle.ownerName,
                    curr->parkedVehicle.sessionId,
                    curr->slotId == selectedSlotId_,
                    !pulseSlotId_.empty() && curr->slotId == pulseSlotId_,
                    [this, sid]() { selectSlot(sid); });

                if (curr->allowedType == pms::VehicleType::TwoWheeler) {
                    zone2WGrid_->addWidget(tile, idx2 / kCols, idx2 % kCols);
                    ++idx2;
                } else {
                    zone4WGrid_->addWidget(tile, idx4 / kCols, idx4 % kCols);
                    ++idx4;
                }
            }

            const int r = lotTable_->rowCount();
            lotTable_->insertRow(r);
            lotTable_->setItem(r, 0, new QTableWidgetItem(toQ(curr->slotId)));
            lotTable_->setItem(r, 1, new QTableWidgetItem(toQ(pms::vehicleTypeToString(curr->allowedType))));
            lotTable_->setItem(r, 2, new QTableWidgetItem(toQ(pms::slotStatusToString(curr->status))));
            if (curr->status == pms::SlotStatus::Occupied) {
                lotTable_->setItem(r, 3, new QTableWidgetItem(QString("#%1").arg(curr->parkedVehicle.sessionId)));
                lotTable_->setItem(r, 4, new QTableWidgetItem(toQ(curr->parkedVehicle.vehicleNumber)));
                lotTable_->setItem(r, 5, new QTableWidgetItem(toQ(curr->parkedVehicle.ownerName)));
                lotTable_->setItem(r, 6, new QTableWidgetItem(toQ(pms::formatTimestamp(curr->parkedVehicle.entryTime))));
            } else {
                for (int c = 3; c <= 6; ++c) lotTable_->setItem(r, c, new QTableWidgetItem("-"));
            }
            curr = curr->next;
        }

        zone2WHdr_->setVisible(idx2 > 0);
        zone2WWrap_->setVisible(idx2 > 0);
        zone4WHdr_->setVisible(idx4 > 0);
        zone4WWrap_->setVisible(idx4 > 0);
        lotEmptyFilterLbl_->setVisible(idx2 == 0 && idx4 == 0);
    }

    void refreshQueues() {
        auto fill = [](QStackedWidget* st, QTableWidget* tbl, const pms::WaitingQueue& q) {
            tbl->setRowCount(0);
            const auto items = q.toVector();
            if (items.empty()) { st->setCurrentIndex(1); return; }
            st->setCurrentIndex(0);
            for (std::size_t i = 0; i < items.size(); ++i) {
                const int r = tbl->rowCount();
                tbl->insertRow(r);
                tbl->setItem(r, 0, new QTableWidgetItem(QString("#%1").arg(i + 1)));
                tbl->setItem(r, 1, new QTableWidgetItem(toQ(items[i].vehicleNumber)));
                tbl->setItem(r, 2, new QTableWidgetItem(toQ(items[i].ownerName)));
                tbl->setItem(r, 3, new QTableWidgetItem(toQ(pms::formatTimestamp(items[i].requestTime))));
            }
        };
        fill(q2Stack_, q2Table_, sys_.queue2W());
        fill(q4Stack_, q4Table_, sys_.queue4W());
    }

    void refreshStack() {
        stackTable_->setRowCount(0);
        const auto items = sys_.history().toVector();
        if (items.empty()) { stackPageContent_->setCurrentIndex(1); return; }
        stackPageContent_->setCurrentIndex(0);
        for (std::size_t i = 0; i < items.size(); ++i) {
            const int r = stackTable_->rowCount();
            stackTable_->insertRow(r);
            auto* posItem = new QTableWidgetItem(i == 0 ? "TOP" : QString::number(i + 1));
            auto* actItem = new QTableWidgetItem(toQ(items[i].actionType));
            if (i == 0) {
                posItem->setForeground(QBrush(QColor("#F59E0B")));
                actItem->setForeground(QBrush(QColor("#F59E0B")));
            }
            stackTable_->setItem(r, 0, posItem);
            stackTable_->setItem(r, 1, actItem);
            stackTable_->setItem(r, 2, new QTableWidgetItem(toQ(items[i].vehicleNumber)));
            stackTable_->setItem(r, 3, new QTableWidgetItem(toQ(items[i].slotId)));
            stackTable_->setItem(r, 4, new QTableWidgetItem(toQ(items[i].details)));
        }
    }

    void refreshSort() {
        const int m = sortMode_->currentIndex();
        sortTable_->setRowCount(0);
        pms::SortStats stats;
        if (m >= 0 && m <= 2) {
            sortTable_->setHorizontalHeaderLabels({"Plate", "Slot", "Type", "Session", "Driver", "Entry Time"});
            auto key = pms::ActiveSortKey::VehicleNumber;
            if (m == 1) key = pms::ActiveSortKey::EntryTime;
            if (m == 2) key = pms::ActiveSortKey::SlotId;
            const auto list = sys_.getSortedActiveVehicles(key, stats);
            sortMetricsLbl_->setText(
                QString("%1 · %2 rows · %3 cmp · %4 moves")
                    .arg(toQ(stats.algorithm)).arg(list.size()).arg(stats.comparisons).arg(stats.moves));
            if (list.empty()) { sortContent_->setCurrentIndex(1); return; }
            sortContent_->setCurrentIndex(0);
            for (const auto& v : list) {
                const int r = sortTable_->rowCount();
                sortTable_->insertRow(r);
                sortTable_->setItem(r, 0, new QTableWidgetItem(toQ(v.vehicleNumber)));
                sortTable_->setItem(r, 1, new QTableWidgetItem(toQ(v.slotId)));
                sortTable_->setItem(r, 2, new QTableWidgetItem(toQ(pms::vehicleTypeToString(v.type))));
                sortTable_->setItem(r, 3, new QTableWidgetItem(QString("#%1").arg(v.sessionId)));
                sortTable_->setItem(r, 4, new QTableWidgetItem(toQ(v.ownerName)));
                sortTable_->setItem(r, 5, new QTableWidgetItem(toQ(pms::formatTimestamp(v.entryTime))));
            }
        } else {
            sortTable_->setHorizontalHeaderLabels({"Session", "Plate", "Slot", "Duration", "Fee", "Exit Time"});
            std::vector<pms::SessionRecord> list;
            if (m == 5) {
                list = sys_.sortCompletedListInPlaceByFee(true);
                sortMetricsLbl_->setText(QString("Linked List Merge Sort · %1 rows").arg(list.size()));
            } else {
                const auto key = (m == 3) ? pms::SessionSortKey::FeeDescending
                                          : pms::SessionSortKey::VehicleNumber;
                list = sys_.getSortedCompletedSessions(key, stats);
                sortMetricsLbl_->setText(
                    QString("%1 · %2 rows · %3 cmp · %4 moves")
                        .arg(toQ(stats.algorithm)).arg(list.size()).arg(stats.comparisons).arg(stats.moves));
            }
            if (list.empty()) { sortContent_->setCurrentIndex(1); return; }
            sortContent_->setCurrentIndex(0);
            for (const auto& s : list) {
                const int r = sortTable_->rowCount();
                sortTable_->insertRow(r);
                sortTable_->setItem(r, 0, new QTableWidgetItem(QString("#%1").arg(s.sessionId)));
                sortTable_->setItem(r, 1, new QTableWidgetItem(toQ(s.vehicleNumber)));
                sortTable_->setItem(r, 2, new QTableWidgetItem(toQ(s.slotId)));
                sortTable_->setItem(r, 3, new QTableWidgetItem(QString("%1 hr").arg(static_cast<int>(s.durationHours))));
                sortTable_->setItem(r, 4, new QTableWidgetItem(QString("Rs %1").arg(static_cast<int>(s.feeAmount))));
                sortTable_->setItem(r, 5, new QTableWidgetItem(toQ(pms::formatTimestamp(s.exitTime))));
            }
        }
    }

    void refreshAdmin() {
        adminTable_->setRowCount(0);
        const pms::SlotNode* curr = sys_.slots().head();
        int idx = 0;
        while (curr != nullptr) {
            const int r = adminTable_->rowCount();
            adminTable_->insertRow(r);
            adminTable_->setItem(r, 0, new QTableWidgetItem(QString("Node %1").arg(idx)));
            adminTable_->setItem(r, 1, new QTableWidgetItem(toQ(curr->slotId)));
            adminTable_->setItem(r, 2, new QTableWidgetItem(toQ(pms::vehicleTypeToString(curr->allowedType))));
            adminTable_->setItem(r, 3, new QTableWidgetItem(toQ(pms::slotStatusToString(curr->status))));
            adminTable_->setItem(r, 4, new QTableWidgetItem(
                curr->status == pms::SlotStatus::Occupied ? toQ(curr->parkedVehicle.vehicleNumber) : "-"));
            ++idx;
            curr = curr->next;
        }
    }
};

void installAsphaltPalette(QApplication& app) {
    app.setStyle(QStyleFactory::create("Fusion"));
    QPalette pal;
    pal.setColor(QPalette::Window, QColor("#111317"));
    pal.setColor(QPalette::WindowText, QColor("#F4F4F5"));
    pal.setColor(QPalette::Base, QColor("#15181E"));
    pal.setColor(QPalette::AlternateBase, QColor("#181B22"));
    pal.setColor(QPalette::ToolTipBase, QColor("#1E222B"));
    pal.setColor(QPalette::ToolTipText, QColor("#F4F4F5"));
    pal.setColor(QPalette::Text, QColor("#E2E8F0"));
    pal.setColor(QPalette::Button, QColor("#1E222B"));
    pal.setColor(QPalette::ButtonText, QColor("#F4F4F5"));
    pal.setColor(QPalette::Highlight, QColor("#252A36"));
    pal.setColor(QPalette::HighlightedText, QColor("#F59E0B"));
    pal.setColor(QPalette::PlaceholderText, QColor("#64748B"));
    app.setPalette(pal);
}

} // namespace

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    installAsphaltPalette(app);

    ParkingGateWindow win;

    if (argc >= 2 && std::string(argv[1]) == "--smoke-test") {
        win.show();
        win.runSmokeTest();
        QApplication::processEvents();
        return 0;
    }

    if (argc >= 3 && std::string(argv[1]) == "--snapshot") {
        const QString outDir = QString::fromLocal8Bit(argv[2]);
        QDir().mkpath(outDir);
        win.show();
        win.setupPreview(0, "S-04");
        QApplication::processEvents();
        win.grab().save(QString("%1/animated_gate.png").arg(outDir));
        return 0;
    }

    win.show();
    return app.exec();
}
