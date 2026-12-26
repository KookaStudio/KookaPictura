#pragma once

#include "icons.h"

#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QToolButton>

namespace pictura {

inline QToolButton* sectionHeader(QWidget* parent, const QString& title, const QString& name,
                           QWidget* content)
{
    auto* header = new QToolButton(parent);
    header->setObjectName(name);
    header->setText(title);
    header->setCheckable(true);
    header->setChecked(true);
    header->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    header->setIcon(icon(QStringLiteral("layers.disclosureDown")));
    header->setIconSize(QSize(12, 12));
    header->setAutoRaise(true);
    header->setFocusPolicy(Qt::StrongFocus);
    QFont bold = header->font();
    bold.setBold(true);
    header->setFont(bold);
    QObject::connect(header, &QToolButton::toggled, content, [content, header](bool on) {
        content->setVisible(on);
        header->setIcon(icon(on ? QStringLiteral("layers.disclosureDown")
                                : QStringLiteral("layers.disclosureRight")));
    });
    return header;
}

// The full-width shaded band a section's toggle sits in.
inline QWidget* sectionBand(QWidget* parent, QToolButton* header)
{
    auto* band = new QWidget(parent);
    band->setObjectName(QStringLiteral("propertiesSectionBand"));
    band->setAttribute(Qt::WA_StyledBackground, true);
    auto* row = new QHBoxLayout(band);
    row->setContentsMargins(2, 1, 2, 1);
    row->addWidget(header);
    row->addStretch();

    return band;
}

} // namespace pictura
