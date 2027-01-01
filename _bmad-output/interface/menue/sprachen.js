/* Die 17 häufigsten Sprachen auf Steam, Stand November 2026, in dieser Reihenfolge. Menüwörter von KI übersetzt, noch nicht von Muttersprachlern geprüft. */
window.SPRACHEN = (() => {
  const EN = 'Play|Settings|Credits|Quit|Resume|Edit interface|Unstuck|Main menu|Quit game|Display|Sound|Language|Controls|Interface|Comfort|Back'.split('|');
  const L = [
    ['en', 'English', EN.join('|')],
    ['zh-CN', '简体中文', '开始游戏|设置|制作人员|退出|继续|编辑界面|脱离卡死|主菜单|退出游戏|显示|声音|语言|操作|界面|舒适度|返回'],
    ['ru', 'Русский', 'Играть|Настройки|Авторы|Выход|Продолжить|Вид интерфейса|Застревание|Главное меню|Выйти из игры|Экран|Звук|Язык|Управление|Интерфейс|Комфорт|Назад'],
    ['es-ES', 'Español (España)', 'Jugar|Ajustes|Créditos|Salir|Continuar|Editar interfaz|Desatascar|Menú principal|Salir del juego|Pantalla|Sonido|Idioma|Controles|Interfaz|Comodidad|Atrás'],
    ['pt-BR', 'Português (Brasil)', 'Jogar|Configurações|Créditos|Sair|Continuar|Editar interface|Destravar|Menu principal|Sair do jogo|Tela|Som|Idioma|Controles|Interface|Conforto|Voltar'],
    ['de', 'Deutsch', 'Spielen|Einstellungen|Mitwirkende|Beenden|Weiter|Interface anpassen|Feststecken lösen|Hauptmenü|Spiel beenden|Anzeige|Ton|Sprache|Steuerung|Interface|Komfort|Zurück'],
    ['fr', 'Français', 'Jouer|Paramètres|Crédits|Quitter|Reprendre|Modifier l’interface|Se débloquer|Menu principal|Quitter le jeu|Affichage|Son|Langue|Commandes|Interface|Confort|Retour'],
    ['ja', '日本語', 'プレイ|設定|クレジット|終了|再開|画面配置の編集|スタック解除|メインメニュー|ゲームを終了|画面|サウンド|言語|操作|インターフェース|快適設定|戻る'],
    ['pl', 'Polski', 'Graj|Ustawienia|Twórcy|Wyjdź|Wznów|Edytuj interfejs|Odblokuj postać|Menu główne|Wyjdź z gry|Obraz|Dźwięk|Język|Sterowanie|Interfejs|Komfort|Wstecz'],
    ['ko', '한국어', '플레이|설정|제작진|종료|계속하기|인터페이스 편집|끼임 해결|메인 메뉴|게임 종료|화면|소리|언어|조작|인터페이스|편의|뒤로'],
    ['tr', 'Türkçe', 'Oyna|Ayarlar|Emeği geçenler|Çıkış|Devam et|Arayüzü düzenle|Sıkıştım|Ana menü|Oyundan çık|Görüntü|Ses|Dil|Kontroller|Arayüz|Konfor|Geri'],
    ['zh-TW', '繁體中文', '開始遊戲|設定|製作人員|離開|繼續|編輯介面|脫離卡住|主選單|離開遊戲|顯示|聲音|語言|操作|介面|舒適度|返回'],
    ['es-419', 'Español (Latinoamérica)', 'Jugar|Configuración|Créditos|Salir|Continuar|Editar interfaz|Destrabar|Menú principal|Salir del juego|Pantalla|Sonido|Idioma|Controles|Interfaz|Comodidad|Volver'],
    ['th', 'ไทย', 'เล่น|ตั้งค่า|ผู้จัดทำ|ออก|เล่นต่อ|แก้ไขอินเทอร์เฟซ|แก้ตัวละครติด|เมนูหลัก|ออกจากเกม|การแสดงผล|เสียง|ภาษา|การควบคุม|อินเทอร์เฟซ|ความสบาย|กลับ'],
    ['uk', 'Українська', 'Грати|Налаштування|Автори|Вихід|Продовжити|Змінити інтерфейс|Застрягання|Головне меню|Вийти з гри|Екран|Звук|Мова|Керування|Інтерфейс|Комфорт|Назад'],
    ['it', 'Italiano', 'Gioca|Impostazioni|Riconoscimenti|Esci|Riprendi|Modifica interfaccia|Sbloccati|Menu principale|Esci dal gioco|Schermo|Audio|Lingua|Comandi|Interfaccia|Comfort|Indietro'],
    ['cs', 'Čeština', 'Hrát|Nastavení|Autoři|Konec|Pokračovat|Upravit rozhraní|Uvolnit postavu|Hlavní nabídka|Ukončit hru|Obraz|Zvuk|Jazyk|Ovládání|Rozhraní|Pohodlí|Zpět'],
  ];
  return L.map(([code, name, w]) => { const a = w.split('|'); if (a.length !== EN.length) throw new Error(code); return { code, name, t: Object.fromEntries(EN.map((e, i) => [e, a[i]])) }; });
})();
