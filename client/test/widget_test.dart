import 'package:flutter_test/flutter_test.dart';
import 'package:medialog_signing_client/main.dart';

void main() {
  testWidgets('connection screen renders without making a network request',
      (tester) async {
    await tester.pumpWidget(const MedialogSigningClientApp());

    expect(find.text('Подключение к Signing Service'), findsOneWidget);
    expect(find.text('Проверить соединение'), findsOneWidget);
    expect(find.text('Ожидание проверки'), findsOneWidget);
    expect(find.text('Запросы пока не выполнялись'), findsOneWidget);
  });
}
