import 'package:flutter/services.dart';
import 'package:material_ui/material_ui.dart';

import 'models/health_response.dart';
import 'screens/api_console_screen.dart';
import 'services/signing_service_client.dart';

void main() {
  runApp(const MedialogSigningClientApp());
}

class MedialogSigningClientApp extends StatelessWidget {
  const MedialogSigningClientApp({super.key});

  @override
  Widget build(BuildContext context) {
    const seed = Color(0xFF176B87);
    return MaterialApp(
      title: 'Medialog Signing Client',
      debugShowCheckedModeBanner: false,
      theme: ThemeData(
        colorScheme: ColorScheme.fromSeed(
          seedColor: seed,
          brightness: Brightness.light,
        ),
        useMaterial3: true,
        scaffoldBackgroundColor: const Color(0xFFF4F7FA),
        cardTheme: const CardThemeData(
          elevation: 0,
          margin: EdgeInsets.zero,
          color: Colors.white,
        ),
      ),
      home: const ApiConsoleScreen(),
    );
  }
}

class ConnectionScreen extends StatefulWidget {
  const ConnectionScreen({super.key});

  @override
  State<ConnectionScreen> createState() => _ConnectionScreenState();
}

class _ConnectionScreenState extends State<ConnectionScreen> {
  final _addressController = TextEditingController(
    text: 'https://localhost:8443',
  );
  final _client = SigningServiceClient();
  final List<_DiagnosticEntry> _entries = [];
  HealthResponse? _health;
  bool _checking = false;
  String? _error;
  DateTime? _lastChecked;

  @override
  void dispose() {
    _addressController.dispose();
    _client.close();
    super.dispose();
  }

  Future<void> _checkConnection() async {
    if (_checking) return;
    setState(() {
      _checking = true;
      _error = null;
    });
    final started = DateTime.now();
    _addEntry('GET', '/api/v1/health', 'Выполняется запрос');
    try {
      final result = await _client.checkHealth(_addressController.text);
      if (!mounted) return;
      final elapsed = DateTime.now().difference(started).inMilliseconds;
      setState(() {
        _health = result;
        _lastChecked = DateTime.now();
        _error = result.isHealthy
            ? null
            : 'Служба ответила, но health status или состояние PKI не являются нормальными.';
      });
      _addEntry(
        '200',
        '/api/v1/health',
        'Успешный ответ за $elapsed мс',
        success: result.isHealthy,
      );
    } catch (error) {
      if (!mounted) return;
      setState(() {
        _error = error.toString();
        _health = null;
        _lastChecked = DateTime.now();
      });
      _addEntry('ERROR', '/api/v1/health', error.toString(), success: false);
    } finally {
      if (mounted) setState(() => _checking = false);
    }
  }

  void _addEntry(
    String method,
    String path,
    String message, {
    bool? success,
  }) {
    setState(() {
      _entries.insert(
        0,
        _DiagnosticEntry(
          time: DateTime.now(),
          method: method,
          path: path,
          message: message,
          success: success,
        ),
      );
      if (_entries.length > 50) _entries.removeLast();
    });
  }

  @override
  Widget build(BuildContext context) {
    final wide = MediaQuery.sizeOf(context).width >= 900;
    return Scaffold(
      appBar: AppBar(
        titleSpacing: 28,
        title: const Row(
          children: [
            Icon(Icons.hub_outlined, size: 25),
            SizedBox(width: 12),
            Text(
              'MEDIALOG SIGN',
              style: TextStyle(fontWeight: FontWeight.w800, letterSpacing: 1.1),
            ),
            SizedBox(width: 12),
            Text(
              'TECHNICAL CLIENT',
              style: TextStyle(fontSize: 12, letterSpacing: 1.2),
            ),
          ],
        ),
        backgroundColor: Colors.white,
        surfaceTintColor: Colors.white,
      ),
      body: Center(
        child: ConstrainedBox(
          constraints: const BoxConstraints(maxWidth: 1320),
          child: Padding(
            padding: const EdgeInsets.all(24),
            child: wide
                ? Row(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Expanded(
                        flex: 6,
                        child: SingleChildScrollView(child: _mainColumn()),
                      ),
                      const SizedBox(width: 20),
                      Expanded(
                        flex: 5,
                        child: SingleChildScrollView(child: _diagnosticsCard()),
                      ),
                    ],
                  )
                : ListView(
                    children: [
                      _mainColumn(),
                      const SizedBox(height: 20),
                      _diagnosticsCard(),
                    ],
                  ),
          ),
        ),
      ),
    );
  }

  Widget _mainColumn() {
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        const Text(
          'Подключение к Signing Service',
          style: TextStyle(fontSize: 25, fontWeight: FontWeight.w700),
        ),
        const SizedBox(height: 8),
        Text(
          'Проверка сетевой доступности и состояния серверной PKI.',
          style: TextStyle(color: Colors.blueGrey.shade700),
        ),
        const SizedBox(height: 22),
        Card(
          child: Padding(
            padding: const EdgeInsets.all(22),
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.stretch,
              children: [
                const Text(
                  'АДРЕС СЕРВЕРА',
                  style: TextStyle(
                    fontSize: 11,
                    fontWeight: FontWeight.w800,
                    letterSpacing: 1.1,
                  ),
                ),
                const SizedBox(height: 10),
                TextField(
                  controller: _addressController,
                  keyboardType: TextInputType.url,
                  decoration: const InputDecoration(
                    hintText: 'https://server.example.local:8443',
                    prefixIcon: Icon(Icons.dns_outlined),
                    border: OutlineInputBorder(),
                  ),
                  onSubmitted: (_) => _checkConnection(),
                ),
                const SizedBox(height: 8),
                Text(
                  'Используется HTTPS с обычной системной проверкой TLS-сертификата. '
                  'Недоверенные и просроченные сертификаты не принимаются.',
                  style: TextStyle(
                    fontSize: 12,
                    color: Colors.blueGrey.shade600,
                  ),
                ),
                const SizedBox(height: 18),
                FilledButton.icon(
                  onPressed: _checking ? null : _checkConnection,
                  icon: _checking
                      ? const SizedBox(
                          width: 17,
                          height: 17,
                          child: CircularProgressIndicator(strokeWidth: 2),
                        )
                      : const Icon(Icons.link),
                  label: Text(
                    _checking ? 'Проверка соединения…' : 'Проверить соединение',
                  ),
                  style: FilledButton.styleFrom(
                    padding: const EdgeInsets.symmetric(vertical: 17),
                  ),
                ),
              ],
            ),
          ),
        ),
        const SizedBox(height: 18),
        _connectionStatusCard(),
        if (_health != null) ...[
          const SizedBox(height: 18),
          _pkiCard(_health!),
        ],
      ],
    );
  }

  Widget _connectionStatusCard() {
    final healthy = _health?.isHealthy == true && _error == null;
    final hasResult = _health != null || _error != null;
    final color = !hasResult
        ? Colors.blueGrey
        : healthy
            ? Colors.green
            : Colors.red;
    return Card(
      child: Padding(
        padding: const EdgeInsets.all(20),
        child: Row(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Icon(
              !hasResult
                  ? Icons.radio_button_unchecked
                  : healthy
                      ? Icons.check_circle_outline
                      : Icons.error_outline,
              color: color,
              size: 28,
            ),
            const SizedBox(width: 14),
            Expanded(
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Row(
                    children: [
                      Expanded(
                        child: Text(
                          !hasResult
                              ? 'Ожидание проверки'
                              : healthy
                                  ? 'Служба доступна'
                                  : 'Не удалось подтвердить доступность',
                          style: const TextStyle(
                            fontWeight: FontWeight.w700,
                            fontSize: 16,
                          ),
                        ),
                      ),
                      IconButton(
                        tooltip: 'Скопировать состояние сервера',
                        visualDensity: VisualDensity.compact,
                        onPressed: () => _copyToClipboard(
                          'Состояние сервера',
                          _serverStatusText(),
                        ),
                        icon: const Icon(Icons.copy, size: 18),
                      ),
                    ],
                  ),
                  const SizedBox(height: 5),
                  Text(
                    _error ??
                        (_health == null
                            ? 'Укажите адрес сервера и выполните проверку.'
                            : '${_health!.service} · status: ${_health!.status}'),
                    style: TextStyle(color: Colors.blueGrey.shade700),
                  ),
                  if (_lastChecked != null) ...[
                    const SizedBox(height: 8),
                    Text(
                      'Последняя проверка: ${_formatTime(_lastChecked!)}',
                      style: TextStyle(
                        fontSize: 11,
                        color: Colors.blueGrey.shade500,
                      ),
                    ),
                  ],
                ],
              ),
            ),
          ],
        ),
      ),
    );
  }

  Widget _pkiCard(HealthResponse health) {
    return Card(
      child: Padding(
        padding: const EdgeInsets.all(20),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Row(
              children: [
                const Expanded(
                  child: Text(
                    'СОСТОЯНИЕ СЕРВЕРА И PKI',
                    style: TextStyle(fontSize: 11, fontWeight: FontWeight.w800),
                  ),
                ),
                IconButton(
                  tooltip: 'Скопировать данные сервера и PKI',
                  visualDensity: VisualDensity.compact,
                  onPressed: () => _copyToClipboard(
                    'Состояние сервера и PKI',
                    _pkiStatusText(health),
                  ),
                  icon: const Icon(Icons.copy, size: 18),
                ),
              ],
            ),
            const SizedBox(height: 14),
            _infoRow('Версия службы', health.version ?? 'Не указана'),
            _infoRow('PKI initialized', health.pkiInitialized ? 'Да' : 'Нет'),
            _fingerprintRow('Medialog Root CA', health.rootCaThumbprint),
            _fingerprintRow('Medialog Issuing CA', health.issuingCaThumbprint),
            _fingerprintRow('Server TLS', health.serverCertificateThumbprint),
          ],
        ),
      ),
    );
  }

  Widget _infoRow(String label, String value) => Padding(
        padding: const EdgeInsets.symmetric(vertical: 7),
        child: Row(
          children: [
            Expanded(child: Text(label, style: const TextStyle(fontSize: 13))),
            Flexible(
              child: Text(
                value,
                textAlign: TextAlign.right,
                style: const TextStyle(fontSize: 13, fontWeight: FontWeight.w600),
              ),
            ),
          ],
        ),
      );

  Widget _fingerprintRow(String label, String? value) => Padding(
        padding: const EdgeInsets.symmetric(vertical: 7),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Text(label, style: const TextStyle(fontSize: 12)),
            const SizedBox(height: 4),
            SelectableText(
              value ?? 'Не предоставлен',
              style: const TextStyle(
                fontSize: 11,
                fontFamily: 'Consolas',
                fontWeight: FontWeight.w600,
              ),
            ),
          ],
        ),
      );

  Widget _diagnosticsCard() {
    return Card(
      child: Padding(
        padding: const EdgeInsets.all(20),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Row(
              children: [
                const Expanded(
                  child: Text(
                    'ЖУРНАЛ ДИАГНОСТИКИ',
                    style: TextStyle(fontSize: 11, fontWeight: FontWeight.w800),
                  ),
                ),
                IconButton(
                  tooltip: 'Скопировать журнал диагностики',
                  visualDensity: VisualDensity.compact,
                  onPressed: _entries.isEmpty
                      ? null
                      : () => _copyToClipboard(
                            'Журнал диагностики',
                            _diagnosticsText(),
                          ),
                  icon: const Icon(Icons.copy, size: 18),
                ),
                TextButton.icon(
                  onPressed: _entries.isEmpty
                      ? null
                      : () => setState(_entries.clear),
                  icon: const Icon(Icons.delete_outline, size: 16),
                  label: const Text('Очистить'),
                ),
              ],
            ),
            const Divider(height: 20),
            if (_entries.isEmpty)
              Padding(
                padding: const EdgeInsets.symmetric(vertical: 28),
                child: Center(
                  child: Text(
                    'Запросы пока не выполнялись',
                    style: TextStyle(color: Colors.blueGrey.shade500),
                  ),
                ),
              )
            else
              ..._entries.map(
                (entry) => Padding(
                  padding: const EdgeInsets.symmetric(vertical: 9),
                  child: Row(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      SizedBox(
                        width: 68,
                        child: Text(
                          _formatTime(entry.time),
                          style: TextStyle(
                            fontSize: 11,
                            color: Colors.blueGrey.shade500,
                            fontFamily: 'Consolas',
                          ),
                        ),
                      ),
                      Container(
                        width: 58,
                        padding: const EdgeInsets.symmetric(
                          horizontal: 5,
                          vertical: 3,
                        ),
                        decoration: BoxDecoration(
                          color: entry.success == false
                              ? Colors.red.shade50
                              : entry.success == true
                                  ? Colors.green.shade50
                                  : Colors.blueGrey.shade50,
                          borderRadius: BorderRadius.circular(4),
                        ),
                        child: Text(
                          entry.method,
                          textAlign: TextAlign.center,
                          style: const TextStyle(
                            fontSize: 10,
                            fontWeight: FontWeight.w700,
                          ),
                        ),
                      ),
                      const SizedBox(width: 10),
                      Expanded(
                        child: Column(
                          crossAxisAlignment: CrossAxisAlignment.start,
                          children: [
                            Text(
                              entry.path,
                              style: const TextStyle(
                                fontSize: 12,
                                fontWeight: FontWeight.w600,
                              ),
                            ),
                            const SizedBox(height: 3),
                            Text(
                              entry.message,
                              style: TextStyle(
                                fontSize: 11,
                                color: Colors.blueGrey.shade600,
                              ),
                            ),
                          ],
                        ),
                      ),
                    ],
                  ),
                ),
              ),
          ],
        ),
      ),
    );
  }

  String _serverStatusText() {
    final health = _health;
    return [
      'Адрес сервера: ${_addressController.text.trim()}',
      'Состояние: ${health == null ? (_error == null ? 'Ожидание проверки' : 'Ошибка') : health.status}',
      if (health != null) 'Служба: ${health.service}',
      if (health?.version != null) 'Версия: ${health!.version}',
      if (health != null) 'PKI initialized: ${health.pkiInitialized ? 'Да' : 'Нет'}',
      if (health != null) 'Medialog Root CA: ${health.rootCaThumbprint ?? 'Не предоставлен'}',
      if (health != null) 'Medialog Issuing CA: ${health.issuingCaThumbprint ?? 'Не предоставлен'}',
      if (health != null) 'Server TLS: ${health.serverCertificateThumbprint ?? 'Не предоставлен'}',
      if (_lastChecked != null) 'Последняя проверка: ${_lastChecked!.toLocal()}',
      if (_error != null) 'Ошибка: $_error',
    ].join('\n');
  }

  String _pkiStatusText(HealthResponse health) => [
        'Адрес сервера: ${_addressController.text.trim()}',
        'Служба: ${health.service}',
        'Статус: ${health.status}',
        'Версия: ${health.version ?? 'Не указана'}',
        'PKI initialized: ${health.pkiInitialized ? 'Да' : 'Нет'}',
        'Medialog Root CA: ${health.rootCaThumbprint ?? 'Не предоставлен'}',
        'Medialog Issuing CA: ${health.issuingCaThumbprint ?? 'Не предоставлен'}',
        'Server TLS: ${health.serverCertificateThumbprint ?? 'Не предоставлен'}',
        if (_lastChecked != null) 'Последняя проверка: ${_lastChecked!.toLocal()}',
      ].join('\n');

  String _diagnosticsText() => _entries.map((entry) {
        final result = entry.success == null
            ? ''
            : entry.success!
                ? ' [OK]'
                : ' [ERROR]';
        return '${entry.time.toLocal()}  ${entry.method}$result  ${entry.path}\n${entry.message}';
      }).join('\n\n');

  Future<void> _copyToClipboard(String label, String value) async {
    await Clipboard.setData(ClipboardData(text: value));
    if (!mounted) return;
    ScaffoldMessenger.of(context).showSnackBar(
      SnackBar(
        content: Text('$label скопировано'),
        duration: const Duration(seconds: 2),
      ),
    );
  }

  static String _formatTime(DateTime value) {
    final local = value.toLocal();
    return '${local.hour.toString().padLeft(2, '0')}:'
        '${local.minute.toString().padLeft(2, '0')}:'
        '${local.second.toString().padLeft(2, '0')}';
  }
}

class _DiagnosticEntry {
  const _DiagnosticEntry({
    required this.time,
    required this.method,
    required this.path,
    required this.message,
    this.success,
  });

  final DateTime time;
  final String method;
  final String path;
  final String message;
  final bool? success;
}
