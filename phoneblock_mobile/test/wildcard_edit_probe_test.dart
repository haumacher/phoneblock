import 'package:flutter_test/flutter_test.dart';
import 'package:phoneblock_mobile/api.dart' as api;
import 'package:phoneblock_mobile/storage.dart';
import 'package:phoneblock_mobile/wildcard_edit.dart';
import 'package:phoneblock_mobile/wildcard_sync_service.dart';

/// Server-first editing composed with the sync state before and after the migration (#809).
void main() {
  WildcardBlock localRule(String prefix, int id) =>
      WildcardBlock(id: id, prefix: prefix, comment: null, created: DateTime.fromMillisecondsSinceEpoch(1000));

  test('rule deleted on the website meanwhile: local delete, sync then agrees', () async {
    final server = <api.PersonalizedNumber>[];
    final local = [localRule('+4930', 1)];

    final outcome = await removeWildcardServerFirst(
      removeOnServer: () async =>
          classifyWildcardRemoveResponse(404, 'Wildcard not found in personalization list'),
      deleteLocally: () async => local.removeWhere((r) => r.id == 1),
    );

    expect(outcome, WildcardEditOutcome.success);
    expect(local, isEmpty);
    expect(WildcardSyncService.diff(server: server, local: local, migrated: true).isEmpty, isTrue);
  });

  test('before migration: deleting a never-uploaded rule is not re-uploaded', () async {
    final server = <api.PersonalizedNumber>[];
    final local = [localRule('+4930', 1), localRule('+4940', 2)];

    await removeWildcardServerFirst(
      removeOnServer: () async =>
          classifyWildcardRemoveResponse(404, 'Wildcard not found in personalization list'),
      deleteLocally: () async => local.removeWhere((r) => r.id == 1),
    );

    final diff = WildcardSyncService.diff(server: server, local: local, migrated: false);
    expect(diff.toUpload.map((r) => r.prefix), ['+4940']);
  });

  test('deploy outage (Tomcat 404 page) keeps the rule', () async {
    final local = [localRule('+4930', 1)];

    final outcome = await removeWildcardServerFirst(
      removeOnServer: () async => classifyWildcardRemoveResponse(404, '<!doctype html><title>404</title>'),
      deleteLocally: () async => local.removeWhere((r) => r.id == 1),
    );

    expect(outcome, WildcardEditOutcome.failure);
    expect(local, hasLength(1));
  });
}
