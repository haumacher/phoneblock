/// Server-first editing of the user's personal wildcard rules (#809).
///
/// The local `wildcard_blocks` table is a pure copy of the server state: once the migration is
/// done, `WildcardSyncService` deletes every local rule the server lacks and inserts every
/// server rule missing locally. A rule edited only locally (server unreachable) would therefore
/// be reverted silently by the next sync. So an edit goes to the server first and touches the
/// local store only after the server accepted it; a refused edit leaves the local store as it
/// was and is reported to the user.
library;

/// The server's answer to deleting a wildcard rule.
enum WildcardRemoveResult {
  /// The server deleted the rule.
  removed,

  /// The server has no such rule (deleted meanwhile on the website or another device).
  notFound,

  /// The server could not be reached or refused the request.
  failed,
}

/// Body of the server's 404 answer when the user has no such wildcard rule
/// (`PersonalizationServlet.doDelete`).
///
/// Matched on the body because the status alone is ambiguous: a stopped context (e.g. during a
/// deploy) or an unknown user also answers 404, and in those cases the server rule may well
/// still exist.
const String wildcardNotFoundMessage = 'Wildcard not found';

/// Classifies the HTTP answer to `DELETE /api/blacklist/{prefix}?wildcard=true`.
WildcardRemoveResult classifyWildcardRemoveResponse(int statusCode, String body) {
  if (statusCode == 204) return WildcardRemoveResult.removed;
  if (statusCode == 404 && body.startsWith(wildcardNotFoundMessage)) {
    return WildcardRemoveResult.notFound;
  }
  return WildcardRemoveResult.failed;
}

/// Outcome of a wildcard edit, mapped to a snackbar by the UI.
enum WildcardEditOutcome {
  /// Server and local store were both updated.
  success,

  /// The server did not accept the edit; the local store is unchanged.
  failure,
}

/// Adds a wildcard rule: first on the server via [addOnServer], then, only if that succeeded,
/// to the local store via [insertLocally].
///
/// A server call that throws counts as failure.
Future<WildcardEditOutcome> addWildcardServerFirst({
  required Future<bool> Function() addOnServer,
  required Future<void> Function() insertLocally,
}) async {
  final bool accepted;
  try {
    accepted = await addOnServer();
  } catch (_) {
    return WildcardEditOutcome.failure;
  }
  if (!accepted) return WildcardEditOutcome.failure;
  await insertLocally();
  return WildcardEditOutcome.success;
}

/// Removes a wildcard rule: first on the server via [removeOnServer], then, only if the server
/// no longer has it (removed now or already gone), from the local store via [deleteLocally].
///
/// A server call that throws counts as failure.
Future<WildcardEditOutcome> removeWildcardServerFirst({
  required Future<WildcardRemoveResult> Function() removeOnServer,
  required Future<void> Function() deleteLocally,
}) async {
  final WildcardRemoveResult result;
  try {
    result = await removeOnServer();
  } catch (_) {
    return WildcardEditOutcome.failure;
  }
  if (result == WildcardRemoveResult.failed) return WildcardEditOutcome.failure;
  await deleteLocally();
  return WildcardEditOutcome.success;
}
