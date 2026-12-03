import 'dart:convert';
import 'dart:io';

/// Persists non-secret client preferences in the current Windows user profile.
/// The application installation directory may be read-only or replaced on update.
class ClientSettings {
  ClientSettings._();

  static const _fileName = 'settings.json';

  static Directory _settingsDirectory() {
    final appData = Platform.environment['APPDATA'];
    if (appData != null && appData.isNotEmpty) {
      return Directory('$appData\\Medialog\\SigningClient');
    }

    final userProfile = Platform.environment['USERPROFILE'];
    if (userProfile != null && userProfile.isNotEmpty) {
      return Directory('$userProfile\\.medialog-signing-client');
    }

    throw const FileSystemException(
      'Не удалось определить каталог пользовательских настроек Windows.',
    );
  }

  static File _settingsFile() =>
      File('${_settingsDirectory().path}\\$_fileName');

  static Future<String?> loadServerAddress() async {
    try {
      final file = _settingsFile();
      if (!await file.exists()) return null;

      final decoded = jsonDecode(await file.readAsString());
      if (decoded is! Map<String, dynamic>) return null;

      final address = decoded['serverAddress'];
      return address is String && address.trim().isNotEmpty
          ? address
          : null;
    } on FileSystemException {
      return null;
    } on FormatException {
      return null;
    }
  }

  static Future<void> saveServerAddress(String address) async {
    final directory = _settingsDirectory();
    await directory.create(recursive: true);
    final file = File('${directory.path}\\$_fileName');
    await file.writeAsString(
      jsonEncode(<String, dynamic>{'serverAddress': address}),
      flush: true,
    );
  }
}
