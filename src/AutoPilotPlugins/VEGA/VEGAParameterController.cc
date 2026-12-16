#include "VEGAParameterController.h"

#include <limits>

#include <QtCore/QFile>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QRegularExpression>
#include <QtCore/QSet>
#include <QtCore/QSettings>

#include "Fact.h"
#include "MAVLinkLib.h"
#include "ParameterManager.h"
#include "QGCLoggingCategory.h"
#include "VEGAFirmwarePlugin.h"
#include "Vehicle.h"
#include "VehicleLinkManager.h"

QGC_LOGGING_CATEGORY(VEGAParameterControllerLog, "AutoPilotPlugins.VEGA.VEGAParameterController")

namespace {

constexpr const char* kVegaRamUpdatedNotice =
    "Parameter updated in firmware RAM. This change will not survive a reboot.";

QString extractMavlinkParamId(const char* rawId, int maxLen)
{
    const int len = static_cast<int>(strnlen(rawId, static_cast<size_t>(maxLen)));
    return QString::fromLatin1(rawId, len);
}

QString vegaProfileKey(int profile)
{
    return QStringLiteral("VEGA/ConfigProfile/v1/%1").arg(profile);
}

}  // namespace

VEGAParameterEntry::VEGAParameterEntry(QObject* parent)
    : QObject(parent)
{}

QString VEGAParameterEntry::confirmedDisplayValue() const
{
    if (!_presentOnVehicle) {
        return tr("Unavailable");
    }

    return formatValueWithUnits(_confirmedValue);
}

QString VEGAParameterEntry::writeStateLabel() const
{
    switch (static_cast<VEGAParameterController::WriteState>(_writeState)) {
        case VEGAParameterController::WriteState::Loaded:
            return _presentOnVehicle ? tr("Loaded") : tr("Missing");
        case VEGAParameterController::WriteState::ModifiedLocally:
            return tr("Modified (Unsent)");
        case VEGAParameterController::WriteState::WritePending:
            return tr("Write Pending");
        case VEGAParameterController::WriteState::WriteConfirmed:
            return tr("Confirmed in RAM");
        case VEGAParameterController::WriteState::WriteRejected:
            return tr("Rejected");
        case VEGAParameterController::WriteState::WriteTimedOut:
            return tr("Timed Out");
        case VEGAParameterController::WriteState::ConnectionLost:
            return tr("Connection Lost");
    }

    return tr("Unknown");
}

QString VEGAParameterEntry::formatValueWithUnits(int value) const
{
    if (_enumLabels.contains(value)) {
        return QStringLiteral("%1 (%2)").arg(_enumLabels.value(value)).arg(value);
    }

    if (!_units.isEmpty()) {
        return QStringLiteral("%1 %2").arg(value).arg(_units);
    }

    return QString::number(value);
}

VEGAParameterListModel::VEGAParameterListModel(QObject* parent)
    : QAbstractListModel(parent)
{}

int VEGAParameterListModel::rowCount(const QModelIndex& parent) const
{
    if (parent.isValid()) {
        return 0;
    }

    return static_cast<int>(_filteredEntries.size());
}

QVariant VEGAParameterListModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || (index.row() < 0) || (index.row() >= _filteredEntries.size())) {
        return {};
    }

    VEGAParameterEntry* const entry = _filteredEntries.at(index.row());
    switch (role) {
        case EntryRole:
            return QVariant::fromValue(entry);
        case NameRole:
            return entry->name();
        case GroupRole:
            return entry->group();
        case ReadOnlyRole:
            return entry->readOnly();
        case DirtyRole:
            return entry->dirty();
        case WriteStateRole:
            return entry->writeState();
        default:
            return {};
    }
}

QHash<int, QByteArray> VEGAParameterListModel::roleNames() const
{
    return {
        {EntryRole, QByteArrayLiteral("entry")},      {NameRole, QByteArrayLiteral("paramName")},
        {GroupRole, QByteArrayLiteral("paramGroup")}, {ReadOnlyRole, QByteArrayLiteral("paramReadOnly")},
        {DirtyRole, QByteArrayLiteral("paramDirty")}, {WriteStateRole, QByteArrayLiteral("paramWriteState")},
    };
}

VEGAParameterEntry* VEGAParameterListModel::entryAt(int row) const
{
    if ((row < 0) || (row >= _filteredEntries.size())) {
        return nullptr;
    }

    return _filteredEntries.at(row);
}

void VEGAParameterListModel::setEntries(const QList<VEGAParameterEntry*>& entries)
{
    _allEntries = entries;
    for (VEGAParameterEntry* const entry : _allEntries) {
        connect(entry, &VEGAParameterEntry::entryChanged, this, [this, entry]() {
            if (_stateFilter != QLatin1String("All")) {
                rebuildFilter();
                return;
            }
            const int row = static_cast<int>(_filteredEntries.indexOf(entry));
            if (row >= 0) {
                const QModelIndex idx = index(row, 0);
                emit dataChanged(idx, idx);
            }
        });
    }
    rebuildFilter();
}

void VEGAParameterListModel::setFilter(const QString& searchText, const QString& categoryFilter,
                                       const QString& typeFilter, const QString& editableFilter,
                                       const QString& stateFilter)
{
    _searchText = searchText.trimmed();
    _categoryFilter = categoryFilter.isEmpty() ? QStringLiteral("All") : categoryFilter;
    _typeFilter = typeFilter.isEmpty() ? QStringLiteral("All") : typeFilter;
    _editableFilter = editableFilter.isEmpty() ? QStringLiteral("All") : editableFilter;
    _stateFilter = stateFilter.isEmpty() ? QStringLiteral("All") : stateFilter;
    rebuildFilter();
}

void VEGAParameterListModel::rebuildFilter()
{
    beginResetModel();
    _filteredEntries.clear();
    for (VEGAParameterEntry* const entry : _allEntries) {
        if (_matchesFilter(entry)) {
            _filteredEntries.append(entry);
        }
    }
    endResetModel();
    emit countChanged();
}

bool VEGAParameterListModel::_matchesFilter(const VEGAParameterEntry* entry) const
{
    if (!entry) {
        return false;
    }

    if ((_categoryFilter != QLatin1String("All")) && (entry->group() != _categoryFilter)) {
        return false;
    }

    if ((_typeFilter != QLatin1String("All")) && (entry->typeLabel() != _typeFilter)) {
        return false;
    }

    if ((_editableFilter == QLatin1String("Writable")) && entry->readOnly()) {
        return false;
    }
    if ((_editableFilter == QLatin1String("Read-Only")) && !entry->readOnly()) {
        return false;
    }

    const auto writeState = static_cast<VEGAParameterController::WriteState>(entry->writeState());
    if (_stateFilter == QLatin1String("Modified")) {
        if (!entry->dirty() && !entry->isModifiedFromDefault()) {
            return false;
        }
    } else if (_stateFilter == QLatin1String("Pending / Failed")) {
        const bool isPendingOrFailed = (writeState == VEGAParameterController::WriteState::WritePending) ||
                                       (writeState == VEGAParameterController::WriteState::WriteRejected) ||
                                       (writeState == VEGAParameterController::WriteState::WriteTimedOut) ||
                                       (writeState == VEGAParameterController::WriteState::ConnectionLost);
        if (!isPendingOrFailed) {
            return false;
        }
    } else if (_stateFilter == QLatin1String("Missing")) {
        if (entry->presentOnVehicle()) {
            return false;
        }
    }

    if (!_searchText.isEmpty()) {
        const bool matches = entry->name().contains(_searchText, Qt::CaseInsensitive) ||
                             entry->shortDescription().contains(_searchText, Qt::CaseInsensitive) ||
                             entry->longDescription().contains(_searchText, Qt::CaseInsensitive) ||
                             entry->group().contains(_searchText, Qt::CaseInsensitive);
        if (!matches) {
            return false;
        }
    }

    return true;
}

VEGAParameterController::VEGAParameterController(Vehicle* vehicle, QObject* parent)
    : QObject(parent)
    , _vehicle(vehicle)
    , _model(new VEGAParameterListModel(this))
{
    _readbackTimer.setSingleShot(true);
    connect(&_readbackTimer, &QTimer::timeout, this, &VEGAParameterController::_requestReadback);
    _refreshTimer.setSingleShot(true);
    connect(&_refreshTimer, &QTimer::timeout, this, [this]() {
        if (!_refreshCycleActive) {
            return;
        }
        _refreshCycleActive = false;
        for (const auto& name : _refreshPendingNames) {
            if (auto* const entry = entryForName(name)) {
                entry->_presentOnVehicle = false;
                emit entry->entryChanged();
            }
        }
        _missingParameterNames = _refreshPendingNames.values();
        _loadedCount = _entries.size() - _missingParameterNames.size();
        _readState = ReadState::FailedTimeout;
        _readStatusMessage = tr("No fresh reply for %1 settings. Check the link and firmware version.")
                                 .arg(_refreshPendingNames.size());
        _setBanner(_readStatusMessage, BannerSeverity::Error);
        emit stateChanged();
    });
    _loadMetadataCatalog();
    _model->setEntries(_entries);
    if (!_entries.isEmpty()) {
        _selectedEntry = _entries.constFirst();
    }

    _connectVehicleSignals();
    _syncAllFromParameterManager();
}

VEGAParameterController::~VEGAParameterController() = default;

QString VEGAParameterController::readStateLabel() const
{
    switch (_readState) {
        case ReadState::NotLoaded:
            return tr("Not Loaded");
        case ReadState::Loading:
            return tr("Loading");
        case ReadState::Loaded:
            return tr("Loaded");
        case ReadState::PartialMissing:
            return tr("Partial / Missing");
        case ReadState::FailedTimeout:
            return tr("Read Timed Out");
        case ReadState::Disconnected:
            return tr("Disconnected");
    }

    return tr("Unknown");
}

void VEGAParameterController::setSearchText(const QString& searchText)
{
    if (_searchText != searchText) {
        _searchText = searchText;
        _model->setFilter(_searchText, _categoryFilter, _typeFilter, _editableFilter, _stateFilter);
        emit filterChanged();
    }
}

void VEGAParameterController::setCategoryFilter(const QString& categoryFilter)
{
    const QString normalized = categoryFilter.isEmpty() ? QStringLiteral("All") : categoryFilter;
    if (_categoryFilter != normalized) {
        _categoryFilter = normalized;
        _model->setFilter(_searchText, _categoryFilter, _typeFilter, _editableFilter, _stateFilter);
        emit filterChanged();
    }
}

void VEGAParameterController::setTypeFilter(const QString& typeFilter)
{
    const QString normalized = typeFilter.isEmpty() ? QStringLiteral("All") : typeFilter;
    if (_typeFilter != normalized) {
        _typeFilter = normalized;
        _model->setFilter(_searchText, _categoryFilter, _typeFilter, _editableFilter, _stateFilter);
        emit filterChanged();
    }
}

void VEGAParameterController::setEditableFilter(const QString& editableFilter)
{
    const QString normalized = editableFilter.isEmpty() ? QStringLiteral("All") : editableFilter;
    if (_editableFilter != normalized) {
        _editableFilter = normalized;
        _model->setFilter(_searchText, _categoryFilter, _typeFilter, _editableFilter, _stateFilter);
        emit filterChanged();
    }
}

void VEGAParameterController::setStateFilter(const QString& stateFilter)
{
    const QString normalized = stateFilter.isEmpty() ? QStringLiteral("All") : stateFilter;
    if (_stateFilter != normalized) {
        _stateFilter = normalized;
        _model->setFilter(_searchText, _categoryFilter, _typeFilter, _editableFilter, _stateFilter);
        emit filterChanged();
    }
}

VEGAParameterEntry* VEGAParameterController::entryForName(const QString& name) const
{
    return _entriesByName.value(name, nullptr);
}

void VEGAParameterController::selectParameter(const QString& name)
{
    VEGAParameterEntry* const target = _entriesByName.value(name, nullptr);
    if (target && (_selectedEntry != target)) {
        _selectedEntry = target;
        emit selectedEntryChanged();
    }
}

void VEGAParameterController::setDraftText(const QString& name, const QString& text)
{
    VEGAParameterEntry* const entry = _entriesByName.value(name, nullptr);
    if (!entry || entry->readOnly() || name == _pendingParamName) {
        return;
    }

    if (entry->_draftText == text) {
        return;
    }

    entry->_draftText = text;
    _updateEntryDirtyAndValidation(entry, true);
    emit entry->entryChanged();
}

void VEGAParameterController::revertDraft(const QString& name)
{
    VEGAParameterEntry* const entry = _entriesByName.value(name, nullptr);
    if (!entry) {
        return;
    }

    if (_writeInProgress && (_pendingParamName == name)) {
        return;
    }

    entry->_draftText = entry->_presentOnVehicle ? QString::number(entry->_confirmedValue) : QString();
    entry->_statusMessage.clear();
    _updateEntryDirtyAndValidation(entry, true);
    entry->_writeState = static_cast<int>(WriteState::Loaded);
    emit entry->entryChanged();
}

bool VEGAParameterController::applyParameter(const QString& name)
{
    VEGAParameterEntry* const entry = _entriesByName.value(name, nullptr);
    if (!entry) {
        _setBanner(tr("Unknown VEGA parameter: %1").arg(name), BannerSeverity::Error);
        return false;
    }

    if (entry->readOnly()) {
        _setBanner(tr("%1 is read-only on this firmware.").arg(name), BannerSeverity::Warning);
        return false;
    }
    if (!_isLinkConnected()) {
        entry->_writeState = static_cast<int>(WriteState::ConnectionLost);
        entry->_statusMessage = tr("Cannot write %1: vehicle link is disconnected.").arg(name);
        emit entry->entryChanged();
        _setBanner(entry->_statusMessage, BannerSeverity::Error);
        return false;
    }

    ParameterManager* const paramMgr = _vehicle ? _vehicle->parameterManager() : nullptr;
    if (!paramMgr || !paramMgr->parametersReady() || _refreshCycleActive || _readState == ReadState::FailedTimeout ||
        !entry->_presentOnVehicle ||
        !paramMgr->parameterExists(_defaultComponentId(), name)) {
        entry->_writeState = static_cast<int>(WriteState::WriteRejected);
        entry->_statusMessage = tr("Parameter %1 has not been received from the vehicle.").arg(name);
        emit entry->entryChanged();
        _setBanner(entry->_statusMessage, BannerSeverity::Error);
        return false;
    }

    if (_vehicle->armed()) {
        _setBanner(tr("Disarm before changing vehicle parameters."), BannerSeverity::Warning);
        return false;
    }

    if (_writeInProgress || paramMgr->pendingWrites()) {
        const QString blockingName = _pendingParamName.isEmpty() ? tr("another parameter") : _pendingParamName;
        _setBanner(tr("Write already in progress for %1. Wait for acknowledgement or timeout.").arg(blockingName),
                   BannerSeverity::Warning);
        return false;
    }

    qint32 targetValue = 0;
    QString validationError;
    if (!_validateDraft(entry, entry->_draftText, targetValue, validationError)) {
        entry->_draftValid = false;
        entry->_statusMessage = validationError;
        emit entry->entryChanged();
        _setBanner(validationError, BannerSeverity::Error);
        return false;
    }

    if (targetValue == entry->_confirmedValue) {
        entry->_dirty = false;
        entry->_draftValid = true;
        entry->_writeState = static_cast<int>(WriteState::Loaded);
        entry->_statusMessage = tr("Firmware RAM already holds %1.").arg(targetValue);
        emit entry->entryChanged();
        _setBanner(entry->_statusMessage, BannerSeverity::Info);
        return false;
    }

    Fact* const fact = paramMgr->getParameter(ParameterManager::defaultComponentId, name);
    if (!fact || fact->readOnly()) {
        entry->_writeState = static_cast<int>(WriteState::WriteRejected);
        entry->_statusMessage = tr("Parameter %1 Fact instance is unavailable.").arg(name);
        emit entry->entryChanged();
        _setBanner(entry->_statusMessage, BannerSeverity::Error);
        return false;
    }

    _readbackTimer.stop();
    _readbackAttempts = 0;
    _pendingParamName = name;
    _pendingTargetValue = targetValue;
    _pendingFailureClassified = false;
    _pendingStatusReason.clear();
    _writeInProgress = true;

    entry->_draftValid = true;
    entry->_writeState = static_cast<int>(WriteState::WritePending);
    entry->_statusMessage =
        tr("Sending %1 = %2 to firmware RAM; awaiting PARAM_VALUE acknowledgement...").arg(name).arg(targetValue);
    emit entry->entryChanged();
    emit stateChanged();
    _setBanner(entry->_statusMessage, BannerSeverity::Info);

    // A previous timeout may have left the optimistic Fact equal to the retry.
    fact->forceSetRawValue(QVariant::fromValue(targetValue));
    return true;
}

bool VEGAParameterController::applyParameterValue(const QString& name, const QString& rawText)
{
    setDraftText(name, rawText);
    return applyParameter(name);
}

bool VEGAParameterController::retryWrite(const QString& name)
{
    return applyParameter(name);
}

void VEGAParameterController::refreshParameters()
{
    if (!_isLinkConnected() || !_vehicle) {
        _readState = ReadState::Disconnected;
        _readStatusMessage = tr("Cannot refresh parameters: vehicle link is disconnected.");
        emit stateChanged();
        _setBanner(_readStatusMessage, BannerSeverity::Error);
        return;
    }

    if (writeInProgress()) {
        _setBanner(tr("Finish pending write for %1 before refreshing all parameters.").arg(_pendingParamName),
                   BannerSeverity::Warning);
        return;
    }

    ParameterManager* const paramMgr = _vehicle->parameterManager();
    if (!paramMgr) {
        return;
    }

    _readState = ReadState::Loading;
    _readProgress = 0.0;
    _missingParameterNames.clear();
    _refreshPendingNames.clear();
    for (const VEGAParameterEntry* entry : _entries) {
        _refreshPendingNames.insert(entry->_name);
    }
    _refreshCycleActive = true;
    _refreshTimer.start(10000);
    _readStatusMessage = tr("Requesting all %1 parameters from VEGA ARIES RAM...").arg(_entries.size());
    emit stateChanged();

    paramMgr->refreshAllParameters(static_cast<uint8_t>(_defaultComponentId()));
}

void VEGAParameterController::saveLocalProfile()
{
    const auto* const profile = entryForName(QStringLiteral("CFG_PROFILE"));
    if (!profile || !_isLinkConnected() || writeInProgress() || _readState != ReadState::Loaded) {
        _setBanner(tr("Finish reading the board before saving a profile."), BannerSeverity::Warning);
        return;
    }
    QVariantMap values;
    for (const auto* entry : _entries) {
        if (!entry->readOnly() && entry->presentOnVehicle()) {
            values.insert(entry->name(), entry->confirmedValue());
        }
    }
    QSettings settings;
    settings.setValue(vegaProfileKey(profile->confirmedValue()), values);
    settings.sync();
    if (settings.status() != QSettings::NoError) {
        _setBanner(tr("Could not save the local profile."), BannerSeverity::Error);
        return;
    }
    _setBanner(tr("Saved %1 confirmed values on this computer.").arg(values.size()), BannerSeverity::Success);
}

void VEGAParameterController::stageLocalProfile()
{
    const auto* const profile = entryForName(QStringLiteral("CFG_PROFILE"));
    if (!profile || !_isLinkConnected() || writeInProgress() || _readState != ReadState::Loaded) {
        _setBanner(tr("Finish reading the board before loading drafts."), BannerSeverity::Warning);
        return;
    }
    const QVariantMap values = QSettings().value(vegaProfileKey(profile->confirmedValue())).toMap();
    if (values.isEmpty()) {
        _setBanner(tr("No local profile saved for this firmware layout."), BannerSeverity::Warning);
        return;
    }
    for (const auto* entry : _entries) {
        if (!entry->readOnly() && entry->dirty()) {
            _setBanner(tr("Apply or revert the existing drafts first."), BannerSeverity::Warning);
            return;
        }
    }
    int changes = 0;
    for (auto it = values.cbegin(); it != values.cend(); ++it) {
        const auto* const entry = entryForName(it.key());
        if (entry && !entry->readOnly() && entry->presentOnVehicle()) {
            setDraftText(it.key(), it.value().toString());
            changes += entry->dirty() ? 1 : 0;
        }
    }
    _setBanner(tr("%1 drafts loaded. Review the changes before writing.").arg(changes), BannerSeverity::Info);
}

void VEGAParameterController::writeDrafts()
{
    if (writeInProgress() || !_isLinkConnected() || _vehicle->armed() || _readState != ReadState::Loaded) {
        _setBanner(tr("Wait for a disarmed, fully synchronized board."), BannerSeverity::Warning);
        return;
    }
    for (const auto* entry : _entries) {
        if (entry->dirty() && !entry->readOnly()) {
            _draftQueue.insert(entry->name(), entry->draftText());
        }
    }
    if (_draftQueue.isEmpty()) {
        _setBanner(tr("No changed settings to write."), BannerSeverity::Info);
        return;
    }
    _writeNextDraft();
}

void VEGAParameterController::_writeNextDraft()
{
    if (_draftQueue.isEmpty()) {
        return;
    }
    // Revalidate each draft against the board after every acknowledged write.
    for (auto* entry : _entries) {
        const QString name = entry->name();
        if (!_draftQueue.contains(name)) {
            continue;
        }
        if (entry->draftText() != _draftQueue.value(name) || !entry->dirty()) {
            _draftQueue.clear();
            _setBanner(tr("Drafts changed. Review the remaining settings."), BannerSeverity::Warning);
            emit stateChanged();
            return;
        }
        qint32 target = 0;
        QString error;
        if (!_validateDraft(entry, entry->draftText(), target, error)) {
            entry->_draftValid = false;
            entry->_statusMessage = error;
            emit entry->entryChanged();
            continue;
        }
        _draftQueue.remove(name);
        if (!applyParameter(name)) {
            _draftQueue.clear();
            emit stateChanged();
        }
        return;
    }
    _draftQueue.clear();
    _setBanner(tr("Stopped at an invalid draft. Earlier verified writes remain in RAM."), BannerSeverity::Warning);
    emit stateChanged();
}

void VEGAParameterController::clearFilters()
{
    const bool anyChanged = !_searchText.isEmpty() || (_categoryFilter != QLatin1String("All")) ||
                            (_typeFilter != QLatin1String("All")) || (_editableFilter != QLatin1String("All")) ||
                            (_stateFilter != QLatin1String("All"));

    _searchText.clear();
    _categoryFilter = QStringLiteral("All");
    _typeFilter = QStringLiteral("All");
    _editableFilter = QStringLiteral("All");
    _stateFilter = QStringLiteral("All");
    _model->setFilter(_searchText, _categoryFilter, _typeFilter, _editableFilter, _stateFilter);
    if (anyChanged) {
        emit filterChanged();
    }
}

void VEGAParameterController::_onParametersReadyChanged(bool ready)
{
    if (ready) {
        _syncAllFromParameterManager();
    } else if (_isLinkConnected()) {
        _readState = ReadState::Loading;
        _refreshReadSummary();
    }
}

void VEGAParameterController::_onMissingParametersChanged(bool missing)
{
    Q_UNUSED(missing);
    _syncAllFromParameterManager();
}

void VEGAParameterController::_onLoadProgressChanged(float value)
{
    _readProgress = static_cast<double>(value);
    if ((value > 0.0f) && (_readState != ReadState::Loaded) && (_readState != ReadState::PartialMissing)) {
        _readState = ReadState::Loading;
        emit stateChanged();
        return;
    }

    ParameterManager* const paramMgr = _vehicle ? _vehicle->parameterManager() : nullptr;
    if ((value <= 0.0f) && (_readState == ReadState::Loading) && paramMgr && paramMgr->parametersReady()) {
        if (!_refreshCycleActive) {
            _syncAllFromParameterManager();
        }
        return;
    }

    emit stateChanged();
}

void VEGAParameterController::_onPendingWritesChanged(bool pending)
{
    const bool prev = _writeInProgress;
    _writeInProgress = pending || (!_pendingParamName.isEmpty() && !_pendingFailureClassified);
    if (!pending && !_pendingParamName.isEmpty() && _pendingFailureClassified) {
        _draftQueue.clear();
        _readbackTimer.stop();
        _pendingParamName.clear();
        _pendingFailureClassified = false;
        _pendingStatusReason.clear();
        _writeInProgress = false;
    }
    if (prev != _writeInProgress) {
        emit stateChanged();
    }
}

void VEGAParameterController::_onInitialParametersRequestFailed()
{
    _readState = _isLinkConnected() ? ReadState::FailedTimeout : ReadState::Disconnected;
    _readProgress = 0.0;
    _readStatusMessage = (_readState == ReadState::Disconnected)
                             ? tr("Connection lost before parameter table could be downloaded.")
                             : tr("Timed out waiting for VEGA ARIES PARAM_REQUEST_LIST response.");
    _refreshReadSummary();
    _setBanner(_readStatusMessage, BannerSeverity::Error);
}

void VEGAParameterController::_onFactAdded(int componentId, Fact* fact)
{
    if ((componentId != _defaultComponentId()) || !fact) {
        return;
    }

    const QString name = fact->name();
    if (!_entriesByName.contains(name)) {
        return;
    }

    connect(fact, &Fact::vehicleUpdated, this, &VEGAParameterController::_onFactVehicleUpdated, Qt::UniqueConnection);

    _updateEntryFromVehicleValue(name, fact->rawValue().toInt());
    _refreshReadSummary();
}

void VEGAParameterController::_onFactVehicleUpdated(const QVariant& value)
{
    if (_suppressFactVehicleUpdate) {
        return;
    }

    auto* const fact = qobject_cast<Fact*>(sender());
    if (!fact) {
        return;
    }

    const QString name = fact->name();
    if (_entriesByName.contains(name) && name != _pendingParamName) {
        _updateEntryFromVehicleValue(name, value.toInt());
    }
}

void VEGAParameterController::_onParamSetSuccess(int componentId, const QString& paramName)
{
    if (componentId != _defaultComponentId()) {
        return;
    }

    if (!_pendingParamName.isEmpty() && _pendingParamName == paramName && !_pendingFailureClassified) {
        // Wait until the PARAM_SET acknowledgement has finished dispatching.
        _pendingStatusReason.clear();
        _readbackTimer.start(0);
    }
}

void VEGAParameterController::_requestReadback()
{
    if (_pendingParamName.isEmpty()) {
        return;
    }
    if (!_isLinkConnected()) {
        _onLinkStateChanged();
        return;
    }
    ParameterManager* const manager = _vehicle->parameterManager();
    if (!manager || _readbackAttempts >= 2) {
        const QString name = _pendingParamName;
        _onParamSetFailure(_defaultComponentId(), name);
        return;
    }
    ++_readbackAttempts;
    _readbackTimer.start(1800);
    manager->refreshParameter(_defaultComponentId(), _pendingParamName, false);
}

void VEGAParameterController::_onParamSetFailure(int componentId, const QString& paramName)
{
    if (componentId != _defaultComponentId()) {
        return;
    }

    VEGAParameterEntry* const entry = _entriesByName.value(paramName, nullptr);
    if (entry) {
        _restoreFactToConfirmed(paramName, entry->_confirmedValue);
    }

    if (_pendingParamName == paramName) {
        _readbackTimer.stop();
        _draftQueue.clear();
        if (entry && !_pendingFailureClassified) {
            if (!_isLinkConnected()) {
                entry->_writeState = static_cast<int>(WriteState::ConnectionLost);
                entry->_statusMessage = tr("Connection lost before firmware acknowledged write for %1.").arg(paramName);
            } else if (!_pendingStatusReason.isEmpty()) {
                entry->_writeState = static_cast<int>(WriteState::WriteRejected);
                entry->_statusMessage = _pendingStatusReason;
            } else {
                entry->_writeState = static_cast<int>(WriteState::WriteTimedOut);
                entry->_statusMessage =
                    tr("No verified readback for %1. Last confirmed value was %2. Refresh before retrying.")
                        .arg(paramName)
                        .arg(entry->_confirmedValue);
            }
            emit entry->entryChanged();
            _setBanner(entry->_statusMessage, BannerSeverity::Error);
        }

        _pendingParamName.clear();
        _pendingFailureClassified = false;
        _pendingStatusReason.clear();
    }

    ParameterManager* const paramMgr = _vehicle ? _vehicle->parameterManager() : nullptr;
    _writeInProgress = paramMgr ? paramMgr->pendingWrites() : false;
    emit stateChanged();
}

void VEGAParameterController::_onLinkStateChanged()
{
    if (_isLinkConnected()) {
        if (_readState == ReadState::Disconnected && _vehicle->parameterManager() &&
            _vehicle->parameterManager()->parametersReady()) {
            refreshParameters();
        }
        return;
    }

    _readbackTimer.stop();
    _refreshTimer.stop();
    _draftQueue.clear();
    _refreshCycleActive = false;
    _readState = ReadState::Disconnected;
    _readStatusMessage = tr("Link lost. Confirmed values may be stale.");
    _setBanner(_readStatusMessage, BannerSeverity::Error);

    if (!_pendingParamName.isEmpty()) {
        if (VEGAParameterEntry* const entry = _entriesByName.value(_pendingParamName, nullptr)) {
            _restoreFactToConfirmed(_pendingParamName, entry->_confirmedValue);
            entry->_writeState = static_cast<int>(WriteState::ConnectionLost);
            entry->_statusMessage =
                tr("Connection lost while writing %1. Firmware RAM confirmation unavailable.").arg(_pendingParamName);
            emit entry->entryChanged();
            _setBanner(entry->_statusMessage, BannerSeverity::Error);
        }
        _pendingParamName.clear();
        _pendingFailureClassified = false;
        _pendingStatusReason.clear();
    }
    _writeInProgress = false;
    emit stateChanged();
}

void VEGAParameterController::_onMavlinkMessageReceived(const mavlink_message_t& message)
{
    if (!_vehicle || (message.sysid != _vehicle->id())) {
        return;
    }

    if (message.msgid == MAVLINK_MSG_ID_PARAM_VALUE) {
        if (message.compid != static_cast<uint8_t>(_defaultComponentId())) {
            return;
        }

        mavlink_param_value_t paramValue{};
        mavlink_msg_param_value_decode(&message, &paramValue);
        const QString paramName =
            extractMavlinkParamId(paramValue.param_id, MAVLINK_MSG_PARAM_VALUE_FIELD_PARAM_ID_LEN);
        VEGAParameterEntry* const entry = _entriesByName.value(paramName, nullptr);
        if (!entry) {
            return;
        }

        if (paramValue.param_type != MAV_PARAM_TYPE_INT32) {
            if (_pendingParamName == paramName) {
                _draftQueue.clear();
                _pendingFailureClassified = true;
                _pendingStatusReason = tr("Firmware returned unexpected parameter type (%1 instead of Int32) for %2.")
                                           .arg(paramValue.param_type)
                                           .arg(paramName);
                entry->_writeState = static_cast<int>(WriteState::WriteRejected);
                entry->_statusMessage = _pendingStatusReason;
                _restoreFactToConfirmed(paramName, entry->_confirmedValue);
                emit entry->entryChanged();
                _setBanner(_pendingStatusReason, BannerSeverity::Error);
            }
            return;
        }

        mavlink_param_union_t valueUnion{};
        valueUnion.param_float = paramValue.param_value;
        const qint32 incomingInt = valueUnion.param_int32;

        if (_pendingParamName == paramName) {
            if (_readbackAttempts == 0 && incomingInt != _pendingTargetValue && !_pendingFailureClassified) {
                _pendingStatusReason = tr("Board returned %1 for %2. Requested %3.")
                                           .arg(incomingInt).arg(paramName).arg(_pendingTargetValue);
            }
            if (_pendingFailureClassified || _readbackAttempts == 0) {
                return;
            }
            _readbackTimer.stop();
            if (incomingInt == _pendingTargetValue) {
                _updateEntryFromVehicleValue(paramName, incomingInt, true);
                if (!_draftQueue.isEmpty()) {
                    QTimer::singleShot(0, this, &VEGAParameterController::_writeNextDraft);
                }
            } else {
                _pendingFailureClassified = true;
                entry->_presentOnVehicle = true;
                entry->_confirmedValue = incomingInt;
                if (_pendingStatusReason.isEmpty()) {
                    _pendingStatusReason = tr("Firmware rejected %1 = %2; active RAM value remains %3.")
                                               .arg(paramName)
                                               .arg(_pendingTargetValue)
                                               .arg(incomingInt);
                }
                entry->_writeState = static_cast<int>(WriteState::WriteRejected);
                entry->_statusMessage = _pendingStatusReason;
                _updateEntryDirtyAndValidation(entry, false);
                _restoreFactToConfirmed(paramName, incomingInt);
                _draftQueue.clear();
                _pendingParamName.clear();
                _writeInProgress = false;
                emit stateChanged();
                emit entry->entryChanged();
                _setBanner(_pendingStatusReason, BannerSeverity::Error);
            }
        } else {
            _updateEntryFromVehicleValue(paramName, incomingInt, false);
        }
        return;
    }

    if (message.msgid == MAVLINK_MSG_ID_PARAM_ERROR) {
        if (message.compid != static_cast<uint8_t>(_defaultComponentId())) {
            return;
        }
        mavlink_param_error_t paramError{};
        mavlink_msg_param_error_decode(&message, &paramError);
        const QString paramName =
            extractMavlinkParamId(paramError.param_id, MAVLINK_MSG_PARAM_ERROR_FIELD_PARAM_ID_LEN);
        if (!_pendingParamName.isEmpty() && (_pendingParamName == paramName)) {
            VEGAParameterEntry* const entry = _entriesByName.value(paramName, nullptr);
            _draftQueue.clear();
            _pendingFailureClassified = true;
            _pendingStatusReason =
                tr("Firmware rejected %1 (MAV_PARAM_ERROR %2).").arg(paramName).arg(paramError.error);
            if (entry) {
                entry->_writeState = static_cast<int>(WriteState::WriteRejected);
                entry->_statusMessage = _pendingStatusReason;
                _restoreFactToConfirmed(paramName, entry->_confirmedValue);
                emit entry->entryChanged();
            }
            _setBanner(_pendingStatusReason, BannerSeverity::Error);
        }
        return;
    }

    // STATUSTEXT has no transaction ID. An unrelated rejection must not
    // terminate a parameter write.
}

void VEGAParameterController::_loadMetadataCatalog()
{
    QFile file(QStringLiteral(":/FirmwarePlugin/VEGA/VEGAParameterFactMetaData.json"));
    if (!file.open(QFile::ReadOnly)) {
        qCWarning(VEGAParameterControllerLog) << "Failed to open VEGA metadata JSON:" << file.fileName();
        return;
    }

    QJsonParseError parseError{};
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        qCWarning(VEGAParameterControllerLog) << "Failed to parse VEGA metadata JSON:" << parseError.errorString();
        return;
    }

    _availableCategories = {QStringLiteral("All")};
    _availableTypes = {QStringLiteral("All")};

    const QJsonArray params = doc.object().value(QStringLiteral("parameters")).toArray();
    for (int i = 0; i < params.size(); ++i) {
        const QJsonObject obj = params.at(i).toObject();
        const QString name = obj.value(QStringLiteral("name")).toString();
        if (name.isEmpty()) {
            continue;
        }

        auto* const entry = new VEGAParameterEntry(this);
        entry->_name = name;
        entry->_group = obj.value(QStringLiteral("group")).toString(QStringLiteral("General"));
        entry->_index = i;
        entry->_typeLabel = obj.value(QStringLiteral("type")).toString(QStringLiteral("Int32"));
        entry->_units = obj.value(QStringLiteral("units")).toString();
        entry->_shortDescription = obj.value(QStringLiteral("shortDesc")).toString();
        entry->_longDescription = obj.value(QStringLiteral("longDesc")).toString(entry->_shortDescription);
        entry->_defaultValue = static_cast<qint32>(obj.value(QStringLiteral("default")).toInteger());
        entry->_minValue = static_cast<qint32>(obj.value(QStringLiteral("min")).toInteger(entry->_defaultValue));
        entry->_maxValue = static_cast<qint32>(obj.value(QStringLiteral("max")).toInteger(entry->_defaultValue));
        const bool equalRangeConstant =
            (entry->_minValue == entry->_maxValue) && (name != QLatin1String("FRAME_CLASS"));
        entry->_readOnly = obj.value(QStringLiteral("readOnly")).toBool(false) || equalRangeConstant;
        entry->_volatileStorage = obj.value(QStringLiteral("volatile")).toBool(true);
        entry->_confirmedValue = entry->_defaultValue;

        QJsonArray enumValues = obj.value(QStringLiteral("values")).toArray();
        if (enumValues.isEmpty()) {
            enumValues = obj.value(QStringLiteral("enumValues")).toArray();
        }
        for (const QJsonValue& enumItem : enumValues) {
            const QJsonObject enumObj = enumItem.toObject();
            const int enumVal = static_cast<int>(enumObj.value(QStringLiteral("value")).toInteger());
            const QString enumDesc = enumObj.value(QStringLiteral("description")).toString();
            entry->_enumLabels.insert(enumVal, enumDesc);
            entry->_enumOptions.append(QVariantMap{
                {QStringLiteral("value"), enumVal},
                {QStringLiteral("label"), enumDesc},
            });
        }

        if (!_availableCategories.contains(entry->_group)) {
            _availableCategories.append(entry->_group);
        }
        if (!_availableTypes.contains(entry->_typeLabel)) {
            _availableTypes.append(entry->_typeLabel);
        }

        _entries.append(entry);
        _entriesByName.insert(name, entry);
    }
}

void VEGAParameterController::_connectVehicleSignals()
{
    if (!_vehicle) {
        _readState = ReadState::Disconnected;
        return;
    }

    if (ParameterManager* const paramMgr = _vehicle->parameterManager()) {
        connect(paramMgr, &ParameterManager::parametersReadyChanged, this,
                &VEGAParameterController::_onParametersReadyChanged);
        connect(paramMgr, &ParameterManager::missingParametersChanged, this,
                &VEGAParameterController::_onMissingParametersChanged);
        connect(paramMgr, &ParameterManager::loadProgressChanged, this,
                &VEGAParameterController::_onLoadProgressChanged);
        connect(paramMgr, &ParameterManager::pendingWritesChanged, this,
                &VEGAParameterController::_onPendingWritesChanged);
        connect(paramMgr, &ParameterManager::initialParametersRequestFailed, this,
                &VEGAParameterController::_onInitialParametersRequestFailed);
        connect(paramMgr, &ParameterManager::factAdded, this, &VEGAParameterController::_onFactAdded);
        connect(paramMgr, &ParameterManager::_paramSetSuccess, this, &VEGAParameterController::_onParamSetSuccess);
        connect(paramMgr, &ParameterManager::_paramSetFailure, this, &VEGAParameterController::_onParamSetFailure);
    }

    if (VehicleLinkManager* const linkMgr = _vehicle->vehicleLinkManager()) {
        connect(linkMgr, &VehicleLinkManager::communicationLostChanged, this,
                &VEGAParameterController::_onLinkStateChanged);
        connect(linkMgr, &VehicleLinkManager::primaryLinkChanged, this, &VEGAParameterController::_onLinkStateChanged);
    }

    connect(_vehicle, &Vehicle::mavlinkMessageReceived, this, &VEGAParameterController::_onMavlinkMessageReceived);
}

void VEGAParameterController::_syncAllFromParameterManager()
{
    ParameterManager* const paramMgr = _vehicle ? _vehicle->parameterManager() : nullptr;
    if (!paramMgr) {
        _refreshReadSummary();
        return;
    }

    for (VEGAParameterEntry* const entry : _entries) {
        if (paramMgr->parameterExists(ParameterManager::defaultComponentId, entry->_name)) {
            Fact* const fact = paramMgr->getParameter(ParameterManager::defaultComponentId, entry->_name);
            if (fact) {
                connect(fact, &Fact::vehicleUpdated, this, &VEGAParameterController::_onFactVehicleUpdated,
                        Qt::UniqueConnection);
                if (!entry->_presentOnVehicle) {
                    _updateEntryFromVehicleValue(entry->_name, fact->rawValue().toInt());
                }
            }
        }
    }

    _refreshReadSummary();
}

void VEGAParameterController::_updateEntryFromVehicleValue(const QString& name, qint32 confirmedValue,
                                                           bool fromParamSetAck)
{
    VEGAParameterEntry* const entry = _entriesByName.value(name, nullptr);
    if (!entry) {
        return;
    }

    const bool wasDirty = entry->_dirty;
    const bool valueChanged = !entry->_presentOnVehicle || (entry->_confirmedValue != confirmedValue);
    const int prevWriteState = entry->_writeState;
    const bool isFailureState = (prevWriteState == static_cast<int>(WriteState::WriteRejected)) ||
                                (prevWriteState == static_cast<int>(WriteState::WriteTimedOut)) ||
                                (prevWriteState == static_cast<int>(WriteState::ConnectionLost));
    entry->_presentOnVehicle = true;
    entry->_confirmedValue = confirmedValue;
    if (_refreshCycleActive) {
        _refreshPendingNames.remove(name);
        if (_refreshPendingNames.isEmpty()) {
            _refreshCycleActive = false;
            _refreshTimer.stop();
        }
    }

    if (fromParamSetAck) {
        _pendingParamName.clear();
        _pendingFailureClassified = false;
        _pendingStatusReason.clear();
        entry->_draftText = QString::number(confirmedValue);
        entry->_dirty = false;
        entry->_draftValid = true;
        entry->_writeState = static_cast<int>(WriteState::WriteConfirmed);
        entry->_statusMessage = tr(kVegaRamUpdatedNotice);
        _setBanner(entry->_statusMessage, BannerSeverity::Success);

        ParameterManager* const paramMgr = _vehicle ? _vehicle->parameterManager() : nullptr;
        _writeInProgress = paramMgr ? paramMgr->pendingWrites() : false;
        emit entry->entryChanged();
        _refreshReadSummary();
        return;
    }

    if (isFailureState && !valueChanged) {
        return;
    }

    if (!wasDirty || (entry->_draftText.trimmed().toLongLong() == static_cast<qlonglong>(confirmedValue))) {
        entry->_draftText = QString::number(confirmedValue);
        entry->_draftValid = true;
        entry->_dirty = false;
        if (entry->_writeState == static_cast<int>(WriteState::WriteConfirmed)) {
            if (valueChanged) {
                entry->_writeState = static_cast<int>(WriteState::Loaded);
                entry->_statusMessage = tr("Received late/unsolicited firmware RAM update: %1.").arg(confirmedValue);
            }
        } else if (entry->_writeState != static_cast<int>(WriteState::WritePending)) {
            entry->_writeState = static_cast<int>(WriteState::Loaded);
            if (isFailureState && valueChanged) {
                entry->_statusMessage = tr("Received late/unsolicited firmware RAM update: %1.").arg(confirmedValue);
            } else if (valueChanged) {
                entry->_statusMessage.clear();
            }
        }
    } else {
        // An unsolicited/late PARAM_VALUE arrived while user holds an unapplied draft.
        _updateEntryDirtyAndValidation(entry, true);
        if (entry->_writeState == static_cast<int>(WriteState::Loaded) ||
            entry->_writeState == static_cast<int>(WriteState::ModifiedLocally)) {
            entry->_statusMessage = tr("Vehicle reported confirmed value %1 while local draft remains %2.")
                                        .arg(confirmedValue)
                                        .arg(entry->_draftText);
        }
    }

    emit entry->entryChanged();
    _refreshReadSummary();
}

void VEGAParameterController::_refreshReadSummary()
{
    _missingParameterNames.clear();
    _loadedCount = 0;
    for (const VEGAParameterEntry* entry : _entries) {
        if (entry->_presentOnVehicle) {
            ++_loadedCount;
        } else {
            _missingParameterNames.append(entry->_name);
        }
    }

    ParameterManager* const paramMgr = _vehicle ? _vehicle->parameterManager() : nullptr;
    if (!_isLinkConnected()) {
        if (_readState != ReadState::Disconnected) {
            _readState = ReadState::Disconnected;
            _readStatusMessage = tr("Vehicle link disconnected.");
        }
    } else if (!paramMgr) {
        _readState = ReadState::NotLoaded;
        _readStatusMessage = tr("Parameter manager unavailable.");
    } else if (paramMgr->parametersReady() && !_refreshCycleActive) {
        if (paramMgr->missingParameters() || !_missingParameterNames.isEmpty()) {
            _readState = ReadState::PartialMissing;
            _readStatusMessage = tr("Loaded %1 of %2 parameters; %3 missing from vehicle response.")
                                     .arg(_loadedCount)
                                     .arg(_entries.size())
                                     .arg(_missingParameterNames.size());
        } else {
            _readState = ReadState::Loaded;
            _readProgress = 1.0;
            _readStatusMessage = tr("All %1 RAM-only parameters loaded from VEGA ARIES.").arg(_loadedCount);
        }
    } else if (_readState != ReadState::FailedTimeout) {
        if (paramMgr->loadProgress() > 0.0f || _loadedCount > 0) {
            _readState = ReadState::Loading;
            _readStatusMessage =
                tr("Loading parameters from VEGA ARIES (%1/%2)...").arg(_loadedCount).arg(_entries.size());
        } else {
            _readState = (_loadedCount == 0) ? ReadState::Loading : _readState;
            if (_readStatusMessage.isEmpty()) {
                _readStatusMessage = tr("Waiting for parameter list from VEGA ARIES...");
            }
        }
    }

    emit stateChanged();
}

void VEGAParameterController::_setBanner(const QString& message, BannerSeverity severity)
{
    _lastBannerMessage = message;
    _lastBannerSeverity = static_cast<int>(severity);
    emit bannerChanged();
}

bool VEGAParameterController::_validateDraft(const VEGAParameterEntry* entry, const QString& text, qint32& outValue,
                                             QString& outError) const
{
    if (!entry) {
        outError = tr("No parameter selected.");
        return false;
    }

    if (entry->_readOnly) {
        outError = tr("%1 is read-only and cannot be modified.").arg(entry->_name);
        return false;
    }

    const QString trimmed = text.trimmed();
    static const QRegularExpression intPattern(QStringLiteral("^[-+]?[0-9]+$"));
    if (!intPattern.match(trimmed).hasMatch()) {
        outError = tr("Enter a valid signed integer value for %1.").arg(entry->_name);
        return false;
    }

    bool ok = false;
    const qlonglong parsed = trimmed.toLongLong(&ok, 10);
    if (!ok || (parsed < std::numeric_limits<qint32>::min()) || (parsed > std::numeric_limits<qint32>::max())) {
        outError = tr("Value for %1 exceeds 32-bit signed integer limits.").arg(entry->_name);
        return false;
    }

    const qint32 candidate = static_cast<qint32>(parsed);

    if (entry->_name == QLatin1String("FRAME_CLASS")) {
        if (candidate != 1) {
            outError = tr("FRAME_CLASS must be 1 (Quad). No other frame class is supported by firmware.");
            return false;
        }
    } else if (entry->_name == QLatin1String("FRAME_TYPE")) {
        if ((candidate != 0) && (candidate != 1)) {
            outError = tr("FRAME_TYPE must be 0 (Plus) or 1 (X).");
            return false;
        }
    }

    if ((candidate < entry->_minValue) || (candidate > entry->_maxValue)) {
        outError = tr("Value %1 for %2 is out of range [%3, %4].")
                       .arg(candidate)
                       .arg(entry->_name)
                       .arg(entry->_minValue)
                       .arg(entry->_maxValue);
        return false;
    }

    if (entry->_name == QLatin1String("BARO_MIN_PA")) {
        if (const VEGAParameterEntry* const maxEntry = _entriesByName.value(QStringLiteral("BARO_MAX_PA"), nullptr)) {
            if (maxEntry->_presentOnVehicle && (candidate >= maxEntry->_confirmedValue)) {
                outError = tr("BARO_MIN_PA (%1) must be strictly less than active BARO_MAX_PA (%2).")
                               .arg(candidate)
                               .arg(maxEntry->_confirmedValue);
                return false;
            }
        }
    } else if (entry->_name == QLatin1String("BARO_MAX_PA")) {
        if (const VEGAParameterEntry* const minEntry = _entriesByName.value(QStringLiteral("BARO_MIN_PA"), nullptr)) {
            if (minEntry->_presentOnVehicle && (minEntry->_confirmedValue >= candidate)) {
                outError = tr("BARO_MAX_PA (%1) must be strictly greater than active BARO_MIN_PA (%2).")
                               .arg(candidate)
                               .arg(minEntry->_confirmedValue);
                return false;
            }
        }
    }

    // Mirror the ordering rules in sensor_compat.c. A profile can change
    // both sides of a limit, so recheck against the latest board response.
    struct LimitPair {
        const char* lower;
        const char* upper;
        bool strict;
    };
    static constexpr LimitPair pairs[] = {
        {"ATT_ACC_MIN_MG", "ATT_ACC_MAX_MG", true},
        {"BATT_CRIT_LO_MV", "BATT_WARN_LO_MV", false},
        {"BATT_WARN_LO_MV", "BATT_WARN_HI_MV", true},
        {"BATT_WARN_HI_MV", "BATT_CRIT_HI_MV", false},
        {"CPU_WARN_PM", "CPU_CRIT_PM", false},
        {"TEMP_CRIT_LO_C", "TEMP_WARN_LO_C", false},
        {"TEMP_WARN_LO_C", "TEMP_WARN_HI_C", true},
        {"TEMP_WARN_HI_C", "TEMP_CRIT_HI_C", false},
        {"MEM_WARN_PM", "MEM_CRIT_PM", false},
        {"STK_WARN_PM", "STK_CRIT_PM", false},
        {"MIX_IDLE_US", "MIX_MIN_US", false},
        {"MIX_MIN_US", "MIX_MAX_US", true},
    };
    for (const auto& pair : pairs) {
        const bool lower = entry->_name == QLatin1String(pair.lower);
        if (!lower && entry->_name != QLatin1String(pair.upper)) {
            continue;
        }
        const auto* const other = entryForName(QString::fromLatin1(lower ? pair.upper : pair.lower));
        if (!other || !other->presentOnVehicle()) {
            outError = tr("Wait for the related threshold to load.");
            return false;
        }
        const int lo = lower ? candidate : other->confirmedValue();
        const int hi = lower ? other->confirmedValue() : candidate;
        if (lo > hi || (pair.strict && lo == hi)) {
            outError = tr("Required order is %1 %2 %3.")
                           .arg(QString::fromLatin1(pair.lower), pair.strict ? QStringLiteral("<") : QStringLiteral("≤"),
                                QString::fromLatin1(pair.upper));
            return false;
        }
    }

    const bool motorMap = entry->_name == QLatin1String("MOTOR_MAP");
    if (motorMap || entry->_name == QLatin1String("RC_MAP") || entry->_name == QLatin1String("MODE_CH")) {
        const auto* const rc = entryForName(QStringLiteral("RC_MAP"));
        const auto* const mode = entryForName(QStringLiteral("MODE_CH"));
        if (!motorMap && (!rc || !mode || !rc->presentOnVehicle() || !mode->presentOnVehicle())) {
            outError = tr("Wait for both channel settings.");
            return false;
        }
        const int map = entry->_name == QLatin1String("MODE_CH") ? rc->confirmedValue() : candidate;
        const int channel = motorMap ? 0 : (entry == mode ? candidate : mode->confirmedValue());
        int used = 0;
        for (int axis = 0; axis < 4; ++axis) {
            const int index = (map >> (4 * axis)) & 15;
            if ((used & (1 << index)) || (motorMap ? index > 7 : index + 1 == channel)) {
                outError = tr("Choose four distinct valid channels. Reserve a separate channel for the mode switch.");
                return false;
            }
            used |= 1 << index;
        }
    }

    float encoded = 0.0f;
    qint32 decoded = 0;
    if (!VEGAFirmwarePlugin::encodeVegaInt32AsFloat(candidate, encoded) ||
        !VEGAFirmwarePlugin::decodeVegaFloatEncodedInt32(encoded, decoded) || (decoded != candidate)) {
        outError = tr("Value %1 cannot be represented exactly over VEGA float32 wire encoding.").arg(candidate);
        return false;
    }

    outValue = candidate;
    return true;
}

bool VEGAParameterController::_isLinkConnected() const
{
    if (!_vehicle) {
        return false;
    }

    VehicleLinkManager* const linkMgr = _vehicle->vehicleLinkManager();
    return linkMgr && !linkMgr->primaryLink().expired() && !linkMgr->communicationLost();
}

int VEGAParameterController::_defaultComponentId() const
{
    return _vehicle ? _vehicle->defaultComponentId() : static_cast<int>(MAV_COMP_ID_AUTOPILOT1);
}

void VEGAParameterController::_restoreFactToConfirmed(const QString& name, qint32 confirmedValue)
{
    ParameterManager* const paramMgr = _vehicle ? _vehicle->parameterManager() : nullptr;
    if (!paramMgr || !paramMgr->parameterExists(ParameterManager::defaultComponentId, name)) {
        return;
    }

    if (Fact* const fact = paramMgr->getParameter(ParameterManager::defaultComponentId, name)) {
        _suppressFactVehicleUpdate = true;
        fact->containerSetRawValue(QVariant::fromValue(confirmedValue));
        _suppressFactVehicleUpdate = false;
    }
}

void VEGAParameterController::_updateEntryDirtyAndValidation(VEGAParameterEntry* entry, bool clearTransientState)
{
    if (!entry) {
        return;
    }

    if (entry->_readOnly) {
        entry->_dirty = false;
        entry->_draftValid = true;
        return;
    }

    const QString trimmed = entry->_draftText.trimmed();
    bool ok = false;
    const qlonglong parsed = trimmed.toLongLong(&ok, 10);
    entry->_dirty = entry->_presentOnVehicle && (!ok || (parsed != static_cast<qlonglong>(entry->_confirmedValue)));

    qint32 validated = 0;
    QString error;
    entry->_draftValid = _validateDraft(entry, entry->_draftText, validated, error);
    if (!entry->_draftValid) {
        entry->_statusMessage = error;
    } else if (clearTransientState && entry->_dirty) {
        entry->_statusMessage.clear();
    }

    if (clearTransientState && (_pendingParamName != entry->_name)) {
        entry->_writeState =
            entry->_dirty ? static_cast<int>(WriteState::ModifiedLocally) : static_cast<int>(WriteState::Loaded);
    }
}
