#include "SessionEngine.hpp"

#include "Values.hpp"

namespace Horizon {

QVariantMap OpResult::toVariantMap() const {
    return {
        {QStringLiteral("ok"), ok},
        {QStringLiteral("code"), code},
        {QStringLiteral("key"), key},
        {QStringLiteral("detail"), detail},
        {QStringLiteral("values"), values},
        {QStringLiteral("errors"), errors},
        {QStringLiteral("changed"), changed},
        {QStringLiteral("journalDropped"), journalDropped},
        {QStringLiteral("subject"), subject},
        {QStringLiteral("leftOut"), leftOut},
    };
}

SessionEngine::SessionEngine(const SettingsSchema& schema, ICommandRunner& runner, int timeoutMs) :
    m_schema(schema), m_runner(runner), m_timeoutMs(timeoutMs) {}

static QString responseError(const QByteArray& response, const QString& parseCode) {
    return response.trimmed() == "no such option" ? QStringLiteral("missing_option") : parseCode;
}

SessionEngine::ReadOutcome SessionEngine::read(const QStringList& keys) {
    if (keys.isEmpty())
        return {};
    QStringList requests;
    for (const auto& key : keys)
        requests.append(QStringLiteral("j/getoption ") + optionName(key));

    const auto result = m_runner.run({QStringLiteral("--batch"), requests.join(QStringLiteral("; "))}, m_timeoutMs);
    if (!result.started || result.timedOut) {
        ReadOutcome out;
        for (const auto& key : keys)
            out.errors.insert(key, result.started ? QStringLiteral("timeout") : QStringLiteral("process_failed"));
        return out;
    }
    if (result.exitCode != 0)
        return readIndividually(keys);

    // hyprctl --batch separates responses with "\n\n\n"; getoption JSON escapes newlines
    // inside string values, so the separator cannot occur within a response.
    QList<QByteArray> responses;
    responses.reserve(keys.size());
    qsizetype start = 0;
    while (true) {
        const auto at = result.stdOut.indexOf("\n\n\n", start);
        responses.append(result.stdOut.mid(start, at < 0 ? -1 : at - start).trimmed());
        if (at < 0)
            break;
        start = at + 3;
    }
    if (!responses.isEmpty() && responses.last().isEmpty())
        responses.removeLast();
    if (responses.size() != keys.size())
        return readIndividually(keys);

    ReadOutcome out;
    for (int i = 0; i < keys.size(); ++i) {
        const auto* def = m_schema.find(keys[i]);
        if (!def) {
            out.errors.insert(keys[i], QStringLiteral("unknown_key"));
            continue;
        }
        const auto parsed = parseGetOption(*def, responses[i]);
        if (parsed.ok)
            out.values.insert(keys[i], parsed.value);
        else
            out.errors.insert(keys[i], responseError(responses[i], parsed.code));
    }
    return out;
}

SessionEngine::ReadOutcome SessionEngine::readIndividually(const QStringList& keys) {
    ReadOutcome out;
    for (int i = 0; i < keys.size(); ++i) {
        const auto& key = keys[i];
        const auto* def = m_schema.find(key);
        if (!def) {
            out.errors.insert(key, QStringLiteral("unknown_key"));
            continue;
        }
        const auto result = m_runner.run({QStringLiteral("-j"), QStringLiteral("getoption"), optionName(key)}, m_timeoutMs);
        if (!result.started || result.timedOut) {
            // A stalled or missing hyprctl affects every remaining key: report them all
            // explicitly instead of waiting on each one.
            const auto code = result.started ? QStringLiteral("timeout") : QStringLiteral("process_failed");
            for (int j = i; j < keys.size(); ++j)
                out.errors.insert(keys[j], code);
            return out;
        }
        if (result.exitCode != 0) {
            out.errors.insert(key, QStringLiteral("process_failed"));
            continue;
        }
        const auto parsed = parseGetOption(*def, result.stdOut);
        if (parsed.ok)
            out.values.insert(key, parsed.value);
        else
            out.errors.insert(key, responseError(result.stdOut, parsed.code));
    }
    return out;
}

SessionEngine::WriteOutcome SessionEngine::write(const QVariantMap& values, const QVariantMap& expected) {
    QList<std::pair<const SettingDef*, QVariant>> pairs;
    QStringList guards;
    for (auto it = values.cbegin(); it != values.cend(); ++it) {
        const auto* def = m_schema.find(it.key());
        if (!def || !def->sessionWritable())
            return {false, QStringLiteral("invalid_payload"), {}};
        const auto previous = validateRestore(*def, expected.value(it.key()));
        const auto literal = luaLiteral(*def, previous.normalized);
        if (!previous.ok || !literal)
            return {false, QStringLiteral("invalid_payload"), {}};
        guards.append(it.key() + " = " + *literal);
        pairs.append({def, it.value()});
    }
    const auto expression = configExpression(pairs);
    if (!expression)
        return {false, QStringLiteral("invalid_payload"), {}};

    // Check the whole batch in the same Lua call as the mutation. getoption
    // exposes six decimal places for floats and exact integers for switches.
    const auto guarded = QStringLiteral("local expected = {") + guards.join(", ") +
        QStringLiteral("} for k,v in pairs(expected) do "
                       "local x=hl.get_config('plugin.overview.'..k) "
                       "if x~=v and (math.type(v)~='float' or type(x)~='number' or "
                       "string.format('%.6f',x)~=string.format('%.6f',v)) then "
                       "error('horizon_conflict:'..k,0) end end ") + *expression;
    const auto result = m_runner.run({QStringLiteral("eval"), guarded}, m_timeoutMs);
    if (!result.started)
        return {false, QStringLiteral("process_failed"), {}};
    const auto output = QString::fromUtf8(result.stdOut).trimmed();
    // hyprctl returns 7 for a complete server response starting with "error:".
    const bool serverError = result.exitCode == 7 && output.startsWith("error:");
    if (result.timedOut || (result.exitCode != 0 && !serverError) || output.isEmpty())
        return {false, QStringLiteral("write_uncertain"), {}};
    const QString marker = QStringLiteral("error: horizon_conflict:");
    if (output.startsWith(marker) && values.contains(output.mid(marker.size())))
        return {false, QStringLiteral("conflict"), output.mid(marker.size())};
    if (output != QStringLiteral("ok")) {
        // Only explicit per-key parse errors show that hl.config ran.
        if (!output.contains("error setting 'plugin.overview.") && !output.contains("unknown config key 'plugin.overview."))
            return {false, QStringLiteral("write_uncertain"), output.left(500)};
        return {false, QStringLiteral("write_rejected"), output};
    }
    return {true, {}, {}};
}

void SessionEngine::invalidate(OpResult& result, const QString& key, const QString& code, const QVariant& sent) {
    result.values.remove(key);
    result.errors.insert(key, code);
    result.unread.insert(key, code);
    m_unverified.insert(key);
    // Keep the original of an earlier confirmed write. The entry stays suspended
    // until a refresh shows whether the live value is still ours.
    const auto entry = m_journal.find(key);
    if (entry != m_journal.end() && sent.isValid())
        entry->unconfirmed.append(sent);
}

QStringList SessionEngine::journalKeys() const {
    QStringList keys;
    for (auto it = m_journal.cbegin(); it != m_journal.cend(); ++it)
        if (!m_unverified.contains(it.key()))
            keys.append(it.key());
    return keys;
}

// Hyprland narrows Lua numbers to Config::FLOAT before formatting getoption.
static bool matchesWrite(const SettingDef& def, const QVariant& reading, const QVariant& sent) {
    if (def.kind != Kind::Float)
        return sameValue(def, reading, sent);
    return sameValue(def, reading, static_cast<double>(sent.toFloat()));
}

bool SessionEngine::claim(const QString& key, JournalEntry& entry, const QVariant& live) const {
    const auto& def = *m_schema.find(key);
    if (sameValue(def, live, entry.applied))
        return true;
    if (sameValue(def, live, entry.original))
        return false; // back at the original, e.g. a late undo: nothing left to restore
    for (const auto& sent : entry.unconfirmed) {
        if (matchesWrite(def, live, sent)) {
            entry.applied = live;
            entry.unconfirmed.clear();
            return true;
        }
    }
    return false;
}

bool SessionEngine::writeVerified(const QVariantMap& target, const QVariantMap& before, OpResult& result) {
    const auto keys = target.keys();
    const auto written = write(target, before);
    if (written.code == "write_uncertain") {
        // Killing the client does not cancel a request already sent to Hyprland.
        for (const auto& key : keys)
            invalidate(result, key, written.code, target.value(key));
        result.code = written.code;
        result.key = keys.first();
        return false;
    }
    const auto check = read(keys);
    result.values = check.values;
    if (!written.ok && written.code != "write_rejected") {
        // The guard rejected the entire batch before hl.config. Never compensate
        // another client's write, even if it happens to equal our target.
        result.key = written.code == "conflict" ? written.detail : keys.first();
        result.code = written.code;
        result.errors.insert(result.key, result.code);
        for (auto it = check.errors.cbegin(); it != check.errors.cend(); ++it)
            invalidate(result, it.key(), it.value().toString());
        return false;
    }

    QVariantMap restore;
    QString externalKey, failedKey;
    for (const auto& key : keys) {
        const auto* def = m_schema.find(key);
        const auto live = check.values.value(key);
        const bool rejected = written.code == "write_rejected" && written.detail.contains("'plugin.overview." + key + "'");
        if (check.errors.contains(key)) {
            failedKey = key;
            invalidate(result, key, QStringLiteral("rollback_failed"), rejected ? QVariant() : target.value(key));
        } else if (rejected && !sameValue(*def, live, before.value(key))) {
            // A different writer can set the requested value after our rejection.
            // Never compensate or journal a key the server explicitly rejected.
            externalKey = key;
            result.errors.insert(key, QStringLiteral("external_change"));
        } else if (matchesWrite(*def, live, target.value(key))) {
            restore.insert(key, before.value(key));
        } else if (!sameValue(*def, live, before.value(key))) {
            externalKey = key;
            result.errors.insert(key, QStringLiteral("external_change"));
        } else {
            result.errors.insert(key, written.ok ? QStringLiteral("verify_failed") : written.code);
        }
    }
    if (written.ok && result.errors.isEmpty()) {
        result.changed = keys;
        return true;
    }

    result.detail = written.detail.left(500);
    if (result.errors.isEmpty())
        result.errors.insert(keys.first(), written.code);
    result.key = result.errors.firstKey();
    if (!restore.isEmpty()) {
        // The guard checks the exact observed values, including float roundoff.
        const auto rollback = write(restore, check.values);
        if (rollback.code == "write_uncertain") {
            for (const auto& key : restore.keys())
                invalidate(result, key, rollback.code, target.value(key));
            result.code = rollback.code;
            result.key = restore.firstKey();
            return false;
        }
        const auto after = read(restore.keys());
        for (auto it = restore.cbegin(); it != restore.cend(); ++it) {
            const auto* def = m_schema.find(it.key());
            const auto live = after.values.value(it.key());
            if (after.errors.contains(it.key())) {
                failedKey = it.key();
                invalidate(result, it.key(), QStringLiteral("rollback_failed"), target.value(it.key()));
                continue;
            }
            result.values.insert(it.key(), live);
            if (sameValue(*def, live, it.value()))
                continue;
            if (!sameValue(*def, live, check.values.value(it.key()))) {
                externalKey = it.key();
                result.errors.insert(it.key(), QStringLiteral("external_change"));
            } else {
                failedKey = it.key();
                result.errors.insert(it.key(), QStringLiteral("rollback_failed"));
                result.changed.append(it.key());
            }
        }
    }
    if (!failedKey.isEmpty()) {
        result.key  = failedKey;
        result.code = QStringLiteral("rollback_failed");
    } else if (!externalKey.isEmpty()) {
        result.key  = externalKey;
        result.code = QStringLiteral("external_change");
    } else {
        result.code = QStringLiteral("reverted");
    }
    return false;
}

void SessionEngine::reconcileJournal(OpResult& result) {
    // A config reload discards session values; forget journal entries that no longer
    // describe the live state.
    for (auto it = m_journal.begin(); it != m_journal.end();) {
        if (result.values.contains(it.key()) && !claim(it.key(), *it, result.values.value(it.key()))) {
            result.journalDropped.append(it.key());
            it = m_journal.erase(it);
        } else {
            ++it;
        }
    }
}

void SessionEngine::forget(const QStringList& keys) {
    for (const auto& key : keys)
        m_journal.remove(key);
}

OpResult SessionEngine::refresh() {
    OpResult   result;
    result.complete    = true;
    const auto outcome = read(m_schema.keys());
    result.values      = outcome.values;
    result.errors      = outcome.errors;
    for (auto it = outcome.values.cbegin(); it != outcome.values.cend(); ++it)
        m_unverified.remove(it.key());

    reconcileJournal(result);

    result.ok   = outcome.errors.isEmpty();
    result.code = result.ok ? QStringLiteral("refreshed") : QStringLiteral("partial_read");
    if (!result.ok)
        result.key = outcome.errors.firstKey();
    return result;
}

OpResult SessionEngine::apply(const QVariantMap& draft, const QVariantMap& baseline) {
    OpResult result;
    if (draft.isEmpty()) {
        result.ok   = true;
        result.code = QStringLiteral("nothing_to_apply");
        return result;
    }

    QVariantMap target;
    for (auto it = draft.cbegin(); it != draft.cend(); ++it) {
        const auto* def  = m_schema.find(it.key());
        QString     code;
        Validation  valid;
        if (!def)
            code = QStringLiteral("unknown_key");
        else if (!def->sessionWritable())
            code = QStringLiteral("not_writable");
        else if (!(valid = validateEdit(*def, it.value())).ok)
            code = valid.code;
        else if (m_unverified.contains(it.key()))
            code = QStringLiteral("refresh_required");
        else if (!baseline.contains(it.key()))
            code = QStringLiteral("baseline_missing");
        if (!code.isEmpty()) {
            result.code = code;
            result.key  = it.key();
            result.errors.insert(it.key(), code);
            return result;
        }
        target.insert(it.key(), valid.normalized);
    }

    const auto current = read(target.keys());
    result.values = current.values;
    reconcileJournal(result);
    if (!current.errors.isEmpty()) {
        result.code   = QStringLiteral("read_failed");
        result.key    = current.errors.firstKey();
        result.errors = current.errors;
        result.unread = current.errors;
        return result;
    }

    for (auto it = target.cbegin(); it != target.cend(); ++it) {
        const auto* def = m_schema.find(it.key());
        if (!sameValue(*def, current.values.value(it.key()), baseline.value(it.key())))
            result.errors.insert(it.key(), QStringLiteral("conflict"));
    }
    if (!result.errors.isEmpty()) {
        result.code   = QStringLiteral("conflict");
        result.key    = result.errors.firstKey();
        return result;
    }

    QVariantMap changes;
    for (auto it = target.cbegin(); it != target.cend(); ++it)
        if (!sameValue(*m_schema.find(it.key()), current.values.value(it.key()), it.value()))
            changes.insert(it.key(), it.value());
    if (changes.isEmpty()) {
        result.ok     = true;
        result.code   = QStringLiteral("nothing_to_apply");
        return result;
    }

    const bool ok = writeVerified(changes, current.values, result);
    for (const auto& key : result.changed) {
        auto entry = m_journal.value(key, JournalEntry{current.values.value(key), {}, {}});
        entry.applied = result.values.value(key);
        entry.unconfirmed.clear();
        if (sameValue(*m_schema.find(key), entry.applied, entry.original))
            m_journal.remove(key);
        else
            m_journal.insert(key, entry);
    }
    for (auto it = current.values.cbegin(); it != current.values.cend(); ++it)
        if (!changes.contains(it.key()))
            result.values.insert(it.key(), it.value());
    reconcileJournal(result);
    if (ok) {
        result.ok   = true;
        result.code = QStringLiteral("applied");
    }
    return result;
}

OpResult SessionEngine::undo() {
    OpResult result;
    if (m_journal.isEmpty()) {
        result.ok   = true;
        result.code = QStringLiteral("nothing_to_undo");
        return result;
    }

    const auto keys = journalKeys();
    if (keys.isEmpty()) {
        result.code = QStringLiteral("refresh_required");
        result.key  = m_journal.firstKey();
        return result;
    }

    const auto current = read(keys);
    if (!current.errors.isEmpty()) {
        result.code   = QStringLiteral("read_failed");
        result.key    = current.errors.firstKey();
        result.errors = current.errors;
        result.unread = current.errors;
        result.values = current.values;
        return result;
    }
    result.values = current.values;

    QVariantMap restore, applied;
    for (auto it = m_journal.begin(); it != m_journal.end();) {
        if (!keys.contains(it.key())) {
            ++it;
            continue;
        }
        const auto* def  = m_schema.find(it.key());
        const auto  live = current.values.value(it.key());
        if (sameValue(*def, live, it->original)) {
            it = m_journal.erase(it); // already back at the original (e.g. config reload)
            continue;
        }
        if (!claim(it.key(), *it, live)) {
            // Changed by someone else since our write: never overwrite it blindly.
            result.errors.insert(it.key(), QStringLiteral("external_change"));
            result.journalDropped.append(it.key());
            it = m_journal.erase(it);
            continue;
        }
        const auto valid = validateRestore(*def, it->original);
        if (!valid.ok) {
            result.errors.insert(it.key(), valid.code);
            ++it;
            continue;
        }
        restore.insert(it.key(), valid.normalized);
        applied.insert(it.key(), it->applied);
        ++it;
    }

    if (!result.errors.isEmpty()) {
        const bool external = result.errors.values().contains(QStringLiteral("external_change"));
        result.code         = external ? QStringLiteral("external_change") : QStringLiteral("invalid_payload");
        result.key          = result.errors.firstKey();
        return result;
    }
    if (restore.isEmpty()) {
        result.ok   = true;
        result.code = QStringLiteral("undone");
        return result;
    }

    const auto observed = result.values;
    const bool ok = writeVerified(restore, applied, result);
    for (auto it = observed.cbegin(); it != observed.cend(); ++it)
        if (!restore.contains(it.key()))
            result.values.insert(it.key(), it.value());
    if (!ok) {
        if (result.code == "conflict") {
            result.code = QStringLiteral("external_change");
            result.errors.insert(result.key, result.code);
        }
        reconcileJournal(result);
        return result;
    }
    for (const auto& key : restore.keys())
        m_journal.remove(key);
    result.ok   = true;
    result.code = QStringLiteral("undone");
    return result;
}

} // namespace Horizon
