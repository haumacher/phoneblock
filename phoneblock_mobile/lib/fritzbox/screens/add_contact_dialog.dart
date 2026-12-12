import 'package:flutter/material.dart';
import 'package:phoneblock_mobile/fritzbox/fritzbox_contact.dart';
import 'package:phoneblock_mobile/fritzbox/fritzbox_rights.dart';
import 'package:phoneblock_mobile/l10n/app_localizations.dart';
import 'package:phoneblock_mobile/l10n/l10n_extensions.dart';
import 'package:phoneblock_mobile/logging/app_logger.dart';

/// Dialog adding a caller to a Fritz!Box phonebook (issue #831).
///
/// Writes to the remembered phonebook [storedBookId] / [storedBookName]. The
/// phonebook picker is shown if none is remembered, if the remembered one is
/// gone or read-only, or if the user asks to change it. A picked book is
/// passed to [onBookPicked] only after a contact was written to it.
///
/// Pops with the name written, or null if cancelled.
class AddFritzBoxContactDialog extends StatefulWidget {
  /// The number to add.
  final String number;

  /// Access to the Fritz!Box phonebooks.
  final PhonebookContactWriter writer;

  /// ID of the remembered target phonebook, if any.
  final int? storedBookId;

  /// Name of the remembered target phonebook, if any.
  final String? storedBookName;

  /// Remembers the phonebook a contact was successfully written to.
  final Future<void> Function(PhonebookChoice book) onBookPicked;

  const AddFritzBoxContactDialog({
    super.key,
    required this.number,
    required this.writer,
    required this.storedBookId,
    required this.storedBookName,
    required this.onBookPicked,
  });

  @override
  State<AddFritzBoxContactDialog> createState() => _AddFritzBoxContactDialogState();
}

class _AddFritzBoxContactDialogState extends State<AddFritzBoxContactDialog> {
  final _nameController = TextEditingController();
  ContactNumberType _type = ContactNumberType.home;
  bool _vip = false;

  /// Whether the user chooses the phonebook (instead of the stored one).
  bool _picking = false;
  List<PhonebookChoice>? _books;
  int? _selectedBookId;

  bool _busy = false;
  String? _message;
  bool _messageIsError = false;

  bool get _hasStoredBook =>
      widget.storedBookId != null && widget.storedBookName != null;

  @override
  void initState() {
    super.initState();
    if (!_hasStoredBook) {
      _picking = true;
      WidgetsBinding.instance.addPostFrameCallback((_) {
        if (mounted) _loadBooks(context, null, false);
      });
    }
  }

  @override
  void dispose() {
    _nameController.dispose();
    super.dispose();
  }

  void _setMessage(String? message, {bool error = false}) {
    setState(() {
      _message = message;
      _messageIsError = error;
    });
  }

  /// The message for a failure of a Fritz!Box request.
  String _errorText(AppLocalizations l10n, Object error) {
    if (error is PhonebookListUnavailableException) {
      return l10n.addContactPhonebooksUnreadable;
    }
    return refusalMessage(l10n, error) ?? l10n.addContactError(error.toString());
  }

  /// Opens the phonebook picker and fills it, then shows [hint].
  Future<void> _loadBooks(BuildContext context, String? hint, bool hintIsError) async {
    final l10n = context.l10n;
    setState(() {
      _picking = true;
      _busy = true;
      _books = null;
      _message = null;
    });
    List<PhonebookChoice> books;
    try {
      books = await widget.writer.loadPhonebooks();
    } catch (e, s) {
      AppLogger.instance.error('fritzbox', 'addContact: reading phonebooks failed', e, s);
      if (!context.mounted) return;
      setState(() => _busy = false);
      _setMessage(_errorText(l10n, e), error: true);
      return;
    }
    if (!context.mounted) return;
    final writable = books.where((b) => b.writable).toList();
    setState(() {
      _busy = false;
      _books = books;
      _selectedBookId = writable.any((b) => b.id == widget.storedBookId)
          ? widget.storedBookId
          : (writable.isEmpty ? null : writable.first.id);
    });
    if (writable.isEmpty) {
      _setMessage(l10n.addContactNoWritablePhonebook, error: true);
    } else {
      _setMessage(hint ?? l10n.addContactPickPhonebook, error: hintIsError);
    }
  }

  Future<void> _save(BuildContext context) async {
    final l10n = context.l10n;
    final name = _nameController.text.trim();
    if (name.isEmpty) {
      _setMessage(l10n.addContactNameRequired, error: true);
      return;
    }

    final PhonebookChoice? picked;
    final int bookId;
    final String? expectedName;
    if (_picking) {
      picked = _books?.where((b) => b.id == _selectedBookId && b.writable).firstOrNull;
      if (picked == null) {
        _setMessage(l10n.addContactPickPhonebook, error: true);
        return;
      }
      bookId = picked.id;
      expectedName = null; // Just read from the box.
    } else {
      picked = null;
      bookId = widget.storedBookId!;
      expectedName = widget.storedBookName;
    }

    setState(() => _busy = true);
    _setMessage(null);
    ContactWriteStatus status;
    try {
      status = await widget.writer.addContact(
        phonebookId: bookId,
        expectedName: expectedName,
        name: name,
        number: widget.number,
        type: _type,
        vip: _vip,
      );
    } catch (e, s) {
      AppLogger.instance.error('fritzbox', 'addContact: writing contact failed', e, s);
      if (!context.mounted) return;
      setState(() => _busy = false);
      _setMessage(_errorText(l10n, e), error: true);
      return;
    }
    if (!context.mounted) return;

    switch (status) {
      case ContactWriteStatus.written:
        if (picked != null) {
          try {
            await widget.onBookPicked(picked);
          } catch (e, s) {
            // The contact is written; only the choice is not remembered.
            AppLogger.instance.error('fritzbox', 'addContact: storing phonebook failed', e, s);
          }
          if (!context.mounted) return;
        }
        Navigator.of(context).pop(name);
      case ContactWriteStatus.moved:
        await _loadBooks(context, l10n.addContactPhonebookMoved, true);
      case ContactWriteStatus.notWritable:
        await _loadBooks(context, l10n.addContactNotWritable, true);
    }
  }

  String _typeLabel(AppLocalizations l10n, ContactNumberType type) {
    switch (type) {
      case ContactNumberType.home:
        return l10n.numberTypeHome;
      case ContactNumberType.mobile:
        return l10n.numberTypeMobile;
      case ContactNumberType.work:
        return l10n.numberTypeWork;
      case ContactNumberType.faxHome:
        return l10n.numberTypeFaxHome;
      case ContactNumberType.faxWork:
        return l10n.numberTypeFaxWork;
    }
  }

  Widget _buildBookSection(BuildContext context) {
    final l10n = context.l10n;
    if (!_picking) {
      return Row(
        children: [
          Expanded(
            child: Text('${l10n.addContactPhonebook}: ${widget.storedBookName}'),
          ),
          TextButton(
            onPressed: _busy ? null : () => _loadBooks(context, null, false),
            child: Text(l10n.addContactChangePhonebook),
          ),
        ],
      );
    }
    final books = _books;
    if (books == null) {
      return const SizedBox.shrink();
    }
    return DropdownButtonFormField<int>(
      // A reloaded list starts with a fresh selection.
      key: ObjectKey(books),
      isExpanded: true,
      initialValue: _selectedBookId,
      decoration: InputDecoration(labelText: l10n.addContactPhonebook),
      items: [
        for (final b in books)
          DropdownMenuItem<int>(
            value: b.id,
            enabled: b.writable,
            child: Text(
              b.writable ? b.name : l10n.phonebookReadOnly(b.name),
              overflow: TextOverflow.ellipsis,
              style: b.writable ? null : TextStyle(color: Theme.of(context).disabledColor),
            ),
          ),
      ],
      onChanged: _busy ? null : (id) => setState(() => _selectedBookId = id),
    );
  }

  @override
  Widget build(BuildContext context) {
    final l10n = context.l10n;
    final theme = Theme.of(context);
    return AlertDialog(
      title: Text(l10n.addContactTitle),
      content: SingleChildScrollView(
        child: Column(
          mainAxisSize: MainAxisSize.min,
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Text(widget.number, style: const TextStyle(fontWeight: FontWeight.bold)),
            const SizedBox(height: 8),
            TextField(
              controller: _nameController,
              autofocus: true,
              maxLength: maxContactNameLength,
              textCapitalization: TextCapitalization.words,
              decoration: InputDecoration(labelText: l10n.addContactName),
            ),
            DropdownButtonFormField<ContactNumberType>(
              isExpanded: true,
              initialValue: _type,
              decoration: InputDecoration(labelText: l10n.addContactNumberType),
              items: [
                for (final t in ContactNumberType.values)
                  DropdownMenuItem(value: t, child: Text(_typeLabel(l10n, t))),
              ],
              onChanged: _busy ? null : (t) => setState(() => _type = t ?? _type),
            ),
            CheckboxListTile(
              contentPadding: EdgeInsets.zero,
              dense: true,
              controlAffinity: ListTileControlAffinity.leading,
              value: _vip,
              title: Text(l10n.addContactVip),
              onChanged: _busy ? null : (v) => setState(() => _vip = v ?? false),
            ),
            _buildBookSection(context),
            if (_busy)
              const Padding(
                padding: EdgeInsets.only(top: 12),
                child: LinearProgressIndicator(),
              ),
            if (_message != null)
              Padding(
                padding: const EdgeInsets.only(top: 12),
                child: Text(
                  _message!,
                  style: TextStyle(
                    color: _messageIsError ? theme.colorScheme.error : null,
                  ),
                ),
              ),
          ],
        ),
      ),
      actions: [
        TextButton(
          onPressed: () => Navigator.of(context).pop(),
          child: Text(l10n.cancel),
        ),
        TextButton(
          onPressed: _busy ? null : () => _save(context),
          child: Text(l10n.save),
        ),
      ],
    );
  }
}
