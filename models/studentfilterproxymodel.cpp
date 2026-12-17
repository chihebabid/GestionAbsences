#include "studentfilterproxymodel.h"

namespace {
    // Minuscules sans accents, pour une recherche tolérante
    QString normalize(const QString &text) {
        const QString decomposed {text.normalized(QString::NormalizationForm_D)};
        QString result;
        result.reserve(decomposed.size());
        for (const QChar c : decomposed) {
            if (c.category() != QChar::Mark_NonSpacing)
                result += c;
        }
        return result.toCaseFolded();
    }
}

StudentFilterProxyModel::StudentFilterProxyModel(QObject *parent)
    : QSortFilterProxyModel{parent}
{
    setSortCaseSensitivity(Qt::CaseInsensitive);
    setSortLocaleAware(true);
}

QString StudentFilterProxyModel::filterText() const {
    return m_filterText;
}

void StudentFilterProxyModel::setFilterText(const QString &text) {
    if (m_filterText == text)
        return;
    beginRefilter();
    m_filterText = text;
    m_normalizedFilter = normalize(text.trimmed());
    endRefilter();
    emit filterTextChanged();
}

QStringList StudentFilterProxyModel::searchRoles() const {
    return m_searchRoles;
}

void StudentFilterProxyModel::setSearchRoles(const QStringList &roles) {
    if (m_searchRoles == roles)
        return;
    beginRefilter();
    m_searchRoles = roles;
    endRefilter();
    emit searchRolesChanged();
}

bool StudentFilterProxyModel::descending() const {
    return sortOrder() == Qt::DescendingOrder;
}

int StudentFilterProxyModel::sourceRow(int proxyRow) const {
    return mapToSource(index(proxyRow, 0)).row();
}

void StudentFilterProxyModel::toggleSort(int column, bool descendingFirst) {
    const Qt::SortOrder first {descendingFirst ? Qt::DescendingOrder : Qt::AscendingOrder};
    const Qt::SortOrder second {descendingFirst ? Qt::AscendingOrder : Qt::DescendingOrder};
    if (sortColumn() != column) {
        sort(column, first);
    } else if (sortOrder() == first) {
        sort(column, second);
    } else {
        // Retour à l'ordre du modèle source (alphabétique)
        sort(-1);
    }
    emit sortChanged();
}

bool StudentFilterProxyModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const {
    if (m_normalizedFilter.isEmpty() || !sourceModel())
        return true;
    const auto roles {sourceModel()->roleNames()};
    const QModelIndex idx {sourceModel()->index(sourceRow, 0, sourceParent)};
    for (const QString &name : m_searchRoles) {
        const int role {roles.key(name.toUtf8(), -1)};
        if (role < 0)
            continue;
        if (normalize(idx.data(role).toString()).contains(m_normalizedFilter))
            return true;
    }
    return false;
}

void StudentFilterProxyModel::beginRefilter() {
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    beginFilterChange();
#endif
}

void StudentFilterProxyModel::endRefilter() {
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
    invalidateRowsFilter();
#endif
}
