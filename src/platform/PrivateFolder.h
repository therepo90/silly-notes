#pragma once

#include <QString>
#include <QStringList>

// Makes a folder private to the current user (ADR 0008): on Windows its ACL gives full control to the user and to
// SYSTEM only, without permissions inherited from the parent, and everything inside inherits that; elsewhere it is
// chmod 700. The notes and the logs live in such folders.
class PrivateFolder final {
public:
    // Creates the folder when missing. Returns an error text, empty on success.
    [[nodiscard]] static QString ensure(const QString& path);
    // Who the folder's ACL lets in, as SID strings ("S-1-5-18" is SYSTEM); empty where there are no ACLs.
    [[nodiscard]] static QStringList grantedSids(const QString& path);
    // The SID of the user running SillyNotes; empty where there are no SIDs.
    [[nodiscard]] static QString currentUserSid();
};
