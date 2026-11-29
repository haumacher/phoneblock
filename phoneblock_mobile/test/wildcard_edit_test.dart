import 'package:flutter_test/flutter_test.dart';
import 'package:phoneblock_mobile/api.dart' as api;
import 'package:phoneblock_mobile/storage.dart';
import 'package:phoneblock_mobile/wildcard_edit.dart';
import 'package:phoneblock_mobile/wildcard_sync_service.dart';

/// Server-first wildcard editing (#809): the local store changes only once the server agreed.
void main() {
  group('addWildcardServerFirst', () {
    test('server accepts: inserted locally once, success', () async {
      var inserts = 0;
      final outcome = await addWildcardServerFirst(
        addOnServer: () async => true,
        insertLocally: () async => inserts++,
      );
      expect(outcome, WildcardEditOutcome.success);
      expect(inserts, 1);
    });

    test('server refuses: nothing inserted, failure', () async {
      var inserts = 0;
      final outcome = await addWildcardServerFirst(
        addOnServer: () async => false,
        insertLocally: () async => inserts++,
      );
      expect(outcome, WildcardEditOutcome.failure);
      expect(inserts, 0);
    });

    test('server call throws (offline): nothing inserted, failure', () async {
      var inserts = 0;
      final outcome = await addWildcardServerFirst(
        addOnServer: () async => throw Exception('no network'),
        insertLocally: () async => inserts++,
      );
      expect(outcome, WildcardEditOutcome.failure);
      expect(inserts, 0);
    });

    test('server is called before the local insert', () async {
      final calls = <String>[];
      await addWildcardServerFirst(
        addOnServer: () async {
          calls.add('server');
          return true;
        },
        insertLocally: () async => calls.add('local'),
      );
      expect(calls, ['server', 'local']);
    });
  });

  group('removeWildcardServerFirst', () {
    Future<(WildcardEditOutcome, int)> remove(Future<WildcardRemoveResult> Function() server) async {
      var deletes = 0;
      final outcome = await removeWildcardServerFirst(
        removeOnServer: server,
        deleteLocally: () async => deletes++,
      );
      return (outcome, deletes);
    }

    test('server removed it: deleted locally, success', () async {
      expect(await remove(() async => WildcardRemoveResult.removed), (WildcardEditOutcome.success, 1));
    });

    test('server no longer has it: deleted locally, success', () async {
      expect(await remove(() async => WildcardRemoveResult.notFound), (WildcardEditOutcome.success, 1));
    });

    test('server refuses: kept locally, failure', () async {
      expect(await remove(() async => WildcardRemoveResult.failed), (WildcardEditOutcome.failure, 0));
    });

    test('server call throws (offline): kept locally, failure', () async {
      expect(await remove(() async => throw Exception('no network')), (WildcardEditOutcome.failure, 0));
    });
  });

  group('classifyWildcardRemoveResponse', () {
    test('204 is removed', () {
      expect(classifyWildcardRemoveResponse(204, ''), WildcardRemoveResult.removed);
    });

    test("the servlet's wildcard-not-found 404 is notFound", () {
      expect(classifyWildcardRemoveResponse(404, 'Wildcard not found in personalization list'),
          WildcardRemoveResult.notFound);
    });

    test('other 404s (stopped context, unknown user) are failures', () {
      expect(classifyWildcardRemoveResponse(404, 'User not found'), WildcardRemoveResult.failed);
      expect(classifyWildcardRemoveResponse(404, '<html><body>HTTP Status 404</body></html>'),
          WildcardRemoveResult.failed);
    });

    test('auth and server errors are failures', () {
      expect(classifyWildcardRemoveResponse(401, 'Please provide login credentials.'),
          WildcardRemoveResult.failed);
      expect(classifyWildcardRemoveResponse(500, ''), WildcardRemoveResult.failed);
      expect(classifyWildcardRemoveResponse(503, ''), WildcardRemoveResult.failed);
    });
  });

  group('probe: a refused edit leaves nothing for the sync to revert', () {
    api.PersonalizedNumber serverRule(String prefix) =>
        api.PersonalizedNumber(phone: prefix, wildcard: true, created: 1000);

    WildcardBlock localRule(String prefix, int id) =>
        WildcardBlock(id: id, prefix: prefix, comment: null, created: DateTime.fromMillisecondsSinceEpoch(1000));

    test('failed add: server and local still agree', () async {
      final server = [serverRule('+4930')];
      final local = [localRule('+4930', 1)];

      final outcome = await addWildcardServerFirst(
        addOnServer: () async => false,
        insertLocally: () async => local.add(localRule('+4940', 2)),
      );

      expect(outcome, WildcardEditOutcome.failure);
      expect(WildcardSyncService.diff(server: server, local: local, migrated: true).isEmpty, isTrue);
    });

    test('failed delete: server and local still agree', () async {
      final server = [serverRule('+4930')];
      final local = [localRule('+4930', 1)];

      final outcome = await removeWildcardServerFirst(
        removeOnServer: () async => WildcardRemoveResult.failed,
        deleteLocally: () async => local.removeWhere((r) => r.id == 1),
      );

      expect(outcome, WildcardEditOutcome.failure);
      expect(WildcardSyncService.diff(server: server, local: local, migrated: true).isEmpty, isTrue);
    });

    test('successful add: the sync keeps the new rule', () async {
      final server = <api.PersonalizedNumber>[];
      final local = <WildcardBlock>[];

      await addWildcardServerFirst(
        addOnServer: () async {
          server.add(serverRule('+4940'));
          return true;
        },
        insertLocally: () async => local.add(localRule('+4940', 1)),
      );

      expect(WildcardSyncService.diff(server: server, local: local, migrated: true).isEmpty, isTrue);
    });
  });
}
