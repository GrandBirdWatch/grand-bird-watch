// VISE copies UTF-8 strings into its native menu. Language numbers come from Language18.h.
// Mexican Spanish shares neutral Spanish text, except for explicit regional overrides.
#pragma once
namespace gbwmenu {
struct Word {
    const char* values[13];
    constexpr Word(const char* en,const char* fr,const char* de,const char* it,const char* es,const char* pt,
                   const char* pl,const char* ru,const char* ko,const char* tw,const char* ja,const char* cn,const char* mx=nullptr)
        :values{en,fr,de,it,es,pt,pl,ru,ko,tw,ja,mx?mx:es,cn}{}
    constexpr const char* operator[](unsigned i)const {return values[i<13?i:0];}
};
constexpr Word pages[]{
    {"Bird debugging","Débogage des oiseaux","Vogeltests","Debug uccelli","Depurar aves","Depuração de aves","Testy ptaków","Отладка птиц","조류 디버그","鳥類除錯","鳥のデバッグ","鸟类调试"},
    {"Phone app","Appli mobile","Handy-App","App del telefono","App del móvil","App do celular","Aplikacja w telefonie","Приложение телефона","휴대폰 앱","手機 App","スマホアプリ","手机 APP","App del celular"},
    {"Find wild birds","Trouver des oiseaux","Wildvögel suchen","Cerca uccelli selvatici","Buscar aves silvestres","Buscar aves silvestres","Szukaj dzikich ptaków","Поиск диких птиц","야생 조류 찾기","尋找野鳥","野鳥を探す","野外查找"},
    {"Behavior and calls","Comportement et cris","Verhalten und Rufe","Comportamento e versi","Conducta y cantos","Hábitos e cantos","Zachowanie i głosy","Поведение и голоса","행동 및 울음소리","行為與鳴聲","行動と鳴き声","行为与鸣声"},
    {"Animation preview","Aperçu des animations","Animationsvorschau","Anteprima animazioni","Vista previa de animaciones","Prévia de animações","Podgląd animacji","Просмотр анимаций","동작 미리 보기","動作預覽","動作プレビュー","动作预览"},
    {"Habitat map","Carte des habitats","Lebensraumkarte","Mappa degli habitat","Mapa de hábitats","Mapa de habitats","Mapa siedlisk","Карта мест обитания","서식지 지도","棲息地地圖","生息地マップ","栖息地地图"},
    {"Diagnostics and maintenance","Diagnostic et entretien","Diagnose und Wartung","Diagnostica e manutenzione","Diagnóstico y mantenimiento","Diagnóstico e manutenção","Diagnostyka i konserwacja","Диагностика и обслуживание","진단 및 유지 관리","診斷與維護","診断とメンテナンス","诊断与维护"},
    {"Back to Grand Bird Watch","Retour à Grand Bird Watch","Zurück zu Grand Bird Watch","Torna a Grand Bird Watch","Volver a Grand Bird Watch","Voltar a Grand Bird Watch","Wróć do Grand Bird Watch","Назад в Grand Bird Watch","Grand Bird Watch로 돌아가기","返回觀鳥主選單","観察メニューに戻る","返回观鸟主菜单"},
    {"Back to bird debugging","Retour au débogage","Zurück zu den Vogeltests","Torna al debug","Volver a depurar aves","Voltar à depuração","Wróć do testów ptaków","Назад к отладке птиц","조류 디버그로 돌아가기","返回鳥類除錯","鳥のデバッグに戻る","返回鸟类调试"}
};
constexpr Word species[]{
    {"Common Kingfisher","Martin-pêcheur d'Europe","Eisvogel","Martin pescatore comune","Martín pescador común","Guarda-rios-comum","Zimorodek zwyczajny","Обыкновенный зимородок","물총새","翠鳥","カワセミ","普通翠鸟","Martín pescador común"},
    {"Black-crowned Night Heron","Bihoreau gris","Nachtreiher","Nitticora","Martinete común","Savacu","Ślepowron zwyczajny","Обыкновенная кваква","해오라기","夜鷺","ゴイサギ","夜鹭","Garza nocturna corona negra"},
    {"Chinese Blackbird","Merle de Chine","Mandarinamsel","Merlo cinese","Mirlo chino","Melro-chinês","Drozd okopcony","Китайский чёрный дрозд","대륙검은지빠귀","烏鶇","クロウタドリ","乌鸫","Mirlo chino"},
    {"Grey Nightjar","Engoulevent jotaka","Graunachtschwalbe","Succiacapre grigio","Chotacabras yotaka","Noitibó-cinzento","Lelek mandżurski","Большой козодой","쏙독새","灰夜鷹","ヨタカ","普通夜鹰","Chotacabras yotaka"}
};
constexpr Word actions[]{
    {"Dive for fish and return","Plonger puis revenir","Fisch erbeuten und zurückfliegen","Pesca in picchiata e ritorno","Pescar en picado y volver","Mergulhar e voltar com o peixe","Nurkowanie i powrót z rybą","Нырок за рыбой и возврат","물고기를 잡고 돌아오기","翠鳥俯衝捕魚並返回","飛び込んで魚を捕り戻る","翠鸟俯冲捕鱼并返回"},
    {"Fly to a nearby branch","Rejoindre une branche proche","Zu einem nahen Ast fliegen","Vola su un ramo vicino","Volar a una rama cercana","Voar até um galho próximo","Lot na pobliską gałąź","Перелёт на соседнюю ветку","근처 나뭇가지로 날기","翠鳥飛上附近樹枝","近くの枝へ飛ぶ","翠鸟飞上附近树枝"},
    {"Stop fishing or perching","Arrêter la pêche ou la pose","Fischen oder Landen beenden","Interrompi pesca o posa","Detener pesca o perchado","Parar pesca ou pouso","Przerwij łowienie lub siadanie","Остановить ловлю или посадку","낚시 또는 착지 중지","停止捕魚或停棲","魚捕りや着枝を中止","停止捕鱼或落枝"},
    {"Dive into water","Plonger dans l’eau","Ins Wasser tauchen","Tuffo in acqua","Zambullirse","Mergulhar na água","Nurkowanie","Нырок в воду","물속으로 뛰어들기","翠鳥俯衝入水","水に飛び込む","翠鸟俯冲入水"},
    {"Carry fish to a perch","Rapporter le poisson","Mit Beute zurückfliegen","Torna sul ramo con il pesce","Volver con el pez","Voltar ao galho com o peixe","Powrót z rybą na gałąź","Возврат на ветку с рыбой","물고기를 물고 돌아오기","翠鳥銜魚返枝","魚をくわえて枝に戻る","翠鸟衔鱼返枝"},
    {"Shake and swallow fish","Secouer et avaler le poisson","Fisch schütteln und schlucken","Scuoti e inghiotti il pesce","Sacudir y tragar el pez","Sacudir e engolir o peixe","Potrząsanie i połykanie ryby","Встряска и глотание рыбы","물고기를 흔들어 삼키기","翠鳥甩魚吞嚥","魚を振って飲み込む","翠鸟甩鱼吞咽"},
    {"Play flight call","Écouter le cri en vol","Flugruf anhören","Ascolta il richiamo in volo","Oír llamada en vuelo","Ouvir chamado em voo","Odtwórz głos w locie","Прослушать крик в полёте","비행 울음소리 듣기","試聽翠鳥飛行叫聲","飛翔時の鳴き声を聴く","试听翠鸟飞行叫声"},
    {"Play perch song","Écouter le chant sur branche","Gesang auf dem Ast anhören","Ascolta il canto sul ramo","Oír el canto en la rama","Ouvir canto no galho","Odtwórz śpiew na gałęzi","Прослушать пение на ветке","나뭇가지 위 노랫소리 듣기","試聽翠鳥枝頭鳴聲","枝でのさえずりを聴く","试听翠鸟枝头鸣声"},
    {"Stand and watch","Observer à l’arrêt","Stehen und beobachten","Osserva da fermo","Vigilar sin moverse","Observar parado","Czuwanie w bezruchu","Неподвижное наблюдение","가만히 서서 살피기","夜鷺靜立觀望","立ち止まって見渡す","夜鹭静立观望"},
    {"Strike at a fish","Happer un poisson","Nach einem Fisch schnappen","Scatto per la cattura","Lanzarse a por un pez","Dar o bote no peixe","Atak na rybę","Бросок за рыбой","목을 뻗어 물고기 잡기","夜鷺伸頸捕魚","首を伸ばして魚を捕る","夜鹭伸颈捕鱼","Lanzarse por un pez"},
    {"Walk and stop","Marcher et s’arrêter","Gehen und anhalten","Cammina e fermati","Caminar y parar","Andar e parar","Marsz z przystankami","Ходьба с остановками","빠르게 걷다 멈추기","烏鶇快走急停","早歩きして止まる","乌鸫快走急停"},
    {"Pull up and eat a worm","Déterrer et avaler un ver","Wurm herausziehen und fressen","Estrai e inghiotti un verme","Sacar y tragar una lombriz","Puxar e engolir uma minhoca","Wyciąganie i połykanie robaka","Добыча и поедание червя","지렁이를 뽑아 삼키기","烏鶇拔出並吞下蚯蚓","ミミズを引き抜いて飲む","乌鸫拔出并吞下蚯蚓"},
    {"Sing with head raised","Chanter la tête levée","Mit erhobenem Kopf singen","Canta a testa alta","Cantar con la cabeza en alto","Cantar de cabeça erguida","Śpiew z uniesioną głową","Пение с поднятой головой","고개 들고 노래하기","烏鶇抬頭鳴唱","頭を上げてさえずる","乌鸫抬头鸣唱"},
    {"Play alarm call","Écouter le cri d’alarme","Warnruf anhören","Ascolta il verso di allarme","Oír llamada de alarma","Ouvir chamado de alerta","Odtwórz głos alarmowy","Прослушать крик тревоги","경계 울음소리 듣기","試聽烏鶇警戒聲","警戒音を聴く","试听乌鸫警戒声"},
    {"Sleep with eyes closed","Dormir les yeux fermés","Mit geschlossenen Augen schlafen","Dormi a occhi chiusi","Dormir con los ojos cerrados","Dormir de olhos fechados","Sen z zamkniętymi oczami","Сон с закрытыми глазами","눈을 감고 잠자기","夜鷹閉眼睡覺","目を閉じて眠る","夜鹰闭眼睡觉"},
    {"Call with open beak","Crier le bec ouvert","Mit offenem Schnabel rufen","Richiamo a becco aperto","Cantar con el pico abierto","Cantar de bico aberto","Wołanie z otwartym dziobem","Крик с открытым клювом","부리를 벌려 울기","夜鷹張嘴鳴叫","くちばしを開けて鳴く","夜鹰张嘴鸣叫"},
    {"Spread wings","Déployer les ailes","Flügel ausbreiten","Spiega le ali","Extender las alas","Abrir as asas","Rozkładanie skrzydeł","Взмах крыльями","날개 펼치기","夜鷹展翅","翼を広げる","夜鹰展翅"}
};
constexpr Word clips[]{
    {"Takeoff","Décollage","Abflug","Decollo","Despegue","Decolagem","Start","Взлёт","이륙","起飛","飛び立つ","起飞"},
    {"Flapping","Battement d’ailes","Flügelschlag","Battito d’ali","Aleteo","Bater de asas","Machanie skrzydłami","Взмахи крыльями","날갯짓","振翅","羽ばたく","振翅"},
    {"Acceleration","Accélération","Beschleunigen","Accelerazione","Aceleración","Aceleração","Przyspieszenie","Ускорение","가속 비행","加速飛行","加速飛行","加速飞行"},
    {"Bounding flight","Vol ondulé","Wellenflug","Volo ondulato","Vuelo ondulado","Voo ondulado","Lot falisty","Волнистый полёт","파상 비행","起伏飛行","波状飛行","起伏飞行"},
    {"Hovering","Vol stationnaire","Rüttelflug","Volo stazionario","Vuelo estático","Voo pairado","Zawis","Зависание","정지 비행","懸停振翅","ホバリング","悬停振翅"},
    {"Landing","Atterrissage","Landung","Atterraggio","Aterrizaje","Pouso","Lądowanie","Посадка","착지","降落","着地","降落"},
    {"Perching","Pose sur branche","Auf Ast sitzen","Posa sul ramo","Posarse","Pousar no galho","Siadanie na gałęzi","На ветке","가지에 앉기","棲枝","枝にとまる","栖枝"},
    {"Bathing","Bain","Baden","Bagno","Baño","Banho","Kąpiel","Купание","목욕","洗澡","水浴び","洗澡"},
    {"Drinking","Boire","Trinken","Bere","Beber","Beber","Picie","Питьё","물 마시기","喝水","水を飲む","喝水"},
    {"Feeding","Repas","Fressen","Nutrimento","Comer","Comer","Jedzenie","Кормление","먹기","進食","餌を食べる","进食"},
    {"Resting","Repos","Ruhen","Riposo","Reposo","Descanso","Odpoczynek","Отдых","쉬기","原地休息","休む","原地休息"},
    {"Turning","Demi-tour","Drehen","Rotazione","Giro","Giro","Obrót","Поворот","돌기","轉身","方向転換","转身"},
    {"Walking","Marche","Gehen","Camminata","Caminar","Andar","Chodzenie","Ходьба","걷기","行走","歩く","行走"},
    {"Running","Course","Laufen","Corsa","Correr","Correr","Bieg","Бег","달리기","奔跑","走る","奔跑"},
    {"Falling","Chute","Stürzen","Caduta","Caída","Queda","Upadek","Падение","쓰러지기","倒地","倒れる","倒地"},
    {"Being carried","Transport","Getragen werden","Trasporto","Transporte","Transporte","Przenoszenie","Перенос","물려 들리기","被叼起","くわえられる","被叼起"},
    {"Distant motion","Vue lointaine","Ferne Bewegung","A distanza","Movimiento lejano","Movimento distante","Ruch w oddali","Дальний план","원거리 동작","遠景動作","遠景の動作","远景动作"}
};
constexpr Word views[]{
    {"Right","Droite","Rechts","Destra","Derecha","Direita","Prawa","Справа","오른쪽","右側","右側","右侧"},
    {"Diagonal","Trois quarts","Schräg","Obliqua","Diagonal","Diagonal","Skos","Под углом","대각선","斜側","斜め","斜侧"},
    {"Front","Face","Vorne","Davanti","Frente","Frente","Przód","Спереди","정면","正面","正面","正面"},
    {"Left","Gauche","Links","Sinistra","Izquierda","Esquerda","Lewa","Слева","왼쪽","左側","左側","左侧"},
    {"Back","Dos","Hinten","Dietro","Detrás","Atrás","Tył","Сзади","뒤","背面","背面","背面"}
};
constexpr Word modes[]{
    {"Follow motion","Suivre le mouvement","Bewegung folgen","Segui movimento","Seguir movimiento","Seguir movimento","Śledź ruch","Следовать","동작 따라가기","跟隨動作","動作に追従","跟随动作"},
    {"In place","Sur place","Am Ort","Sul posto","Posición fija","Posição fixa","W miejscu","На месте","제자리 고정","固定原地","その場で固定","固定原地"}
};
constexpr Word zooms[]{
    {"Full map","Carte entière","Ganze Karte","Mappa intera","Mapa completo","Mapa inteiro","Cała mapa","Вся карта","전체 지도","全圖","マップ全体","全图"},
    {"2 km","2 km","2 km","2 km","2 km","2 km","2 km","2 км","2km","2 公里","2 km","2 公里"},
    {"500 m","500 m","500 m","500 m","500 m","500 m","500 m","500 м","500m","500 公尺","500 m","500 米"},
    {"Pins only","Repères seuls","Nur Marker","Solo indicatori","Solo marcadores","Só marcadores","Same znaczniki","Только метки","표식만","僅顯示標記","マーカーのみ","仅显示标记"}
};
constexpr Word selectSpecies{"Species","Espèce","Vogelart","Specie","Especie","Espécie","Gatunek","Вид","새 종류","選擇鳥種","鳥の種類","选择鸟种"};
constexpr Word selectClip{"Animation","Animation","Animation","Animazione","Animación","Animação","Animacja","Анимация","동작","選擇動作","動作を選択","选择动作"};
constexpr Word variant{"Variant","Variante","Variante","Variante","Variante","Variante","Wariant","Вариант","동작 번호","動作編號","動作番号","动作编号"};
constexpr Word controls[]{
    {"Play once","Lire une fois","Einmal abspielen","Riproduci una volta","Reproducir una vez","Reproduzir uma vez","Odtwórz raz","Воспроизвести один раз","선택한 동작 한 번 재생","播放所選動作一次","選択した動作を一度再生","播放所选动作一次"},
    {"Clear all test birds","Effacer les oiseaux de test","Testvögel entfernen","Rimuovi uccelli di prova","Quitar aves de prueba","Remover aves de teste","Usuń ptaki testowe","Удалить тестовых птиц","테스트 새 모두 제거","清除所有測試鳥","テスト用の鳥をすべて削除","清除所有测试鸟"},
    {"Progress","Progression","Fortschritt","Avanzamento","Progreso","Progresso","Postęp","Ход анимации","동작 진행도","動作進度","動作の進行状況","动作进度"},
    {"View angle","Angle de vue","Blickwinkel","Angolo di visuale","Ángulo de visión","Ângulo de visão","Kąt widzenia","Угол обзора","관찰 각도","觀察角度","視点の角度","观察角度"},
    {"Preview mode","Mode d’aperçu","Vorschaumodus","Modalità anteprima","Modo de vista previa","Modo de prévia","Tryb podglądu","Режим просмотра","미리 보기 방식","預覽方式","プレビュー方式","预览方式"},
    {"Find newest (500 m)","Trouver le plus récent (500 m)","Neuesten finden (500 m)","Cerca il più recente (500 m)","Buscar el más reciente (500 m)","Buscar mais recente (500 m)","Znajdź najnowszego (500 m)","Найти нового (500 м)","최근 발견한 새 찾기 (500m)","尋找最新一隻（500 公尺）","最新の鳥を探す（500 m）","查找最新一只（500 米）"},
    {"Find nearest (500 m)","Trouver le plus proche (500 m)","Nächsten finden (500 m)","Cerca il più vicino (500 m)","Buscar el más cercano (500 m)","Buscar mais próximo (500 m)","Znajdź najbliższego (500 m)","Найти ближайшего (500 м)","가장 가까운 새 찾기 (500m)","尋找最近一隻（500 公尺）","最寄りの鳥を探す（500 m）","查找最近一只（500 米）"},
    {"Last search (500 m)","Dernière recherche (500 m)","Letzte Suche (500 m)","Ultima ricerca (500 m)","Última búsqueda (500 m)","Última busca (500 m)","Ostatnie szukanie (500 m)","Прошлый поиск (500 м)","마지막 검색 (500m)","上次搜尋（500 公尺）","前回の検索（500 m）","上次查找（500 米）"},
    {"Plumage textures","Textures du plumage","Gefiedertexturen","Texture del piumaggio","Texturas del plumaje","Texturas das penas","Tekstury upierzenia","Текстуры оперения","깃털 텍스처","羽色材質","羽のテクスチャ","羽色贴图"},
    {"Result","Résultat","Ergebnis","Risultato","Resultado","Resultado","Wynik","Результат","작업 결과","操作結果","操作結果","操作结果"},
    {"Location","Position","Position","Posizione","Ubicación","Localização","Położenie","Место","위치","定位","位置","定位"},
    {"Field guide name","Nom dans le guide","Name im Vogelführer","Nome nella guida","Nombre en la guía","Nome no guia","Nazwa w atlasie","Имя в справочнике","도감 이름","圖鑑名稱","図鑑の名前","图鉴名称"},
    {"Show habitats on map","Afficher les habitats","Lebensräume anzeigen","Mostra habitat sulla mappa","Mostrar hábitats en el mapa","Mostrar habitats no mapa","Pokaż siedliska na mapie","Показать места обитания","지도에 서식지 표시","地圖顯示棲息地","生息地をマップに表示","地图显示栖息地"},
    {"Map range","Portée de la carte","Kartenausschnitt","Raggio mappa","Alcance del mapa","Alcance do mapa","Zasięg mapy","Радиус карты","지도 범위","地圖範圍","マップ範囲","地图范围"},
    {"Next group of pins","Repères suivants","Nächste Markergruppe","Indicatori successivi","Siguientes marcadores","Próximos marcadores","Kolejne znaczniki","Следующие метки","다음 지도 표식","下一批地圖標記","次のマーカー群","下一批地图标记"},
    {"High perches only","Perchoirs élevés seulement","Nur hohe Sitzäste","Solo posatoi alti","Solo ramas altas","Só poleiros altos","Tylko wysokie gałęzie","Только высокие ветки","높은 횃대만","只看高處棲枝","高い枝のみ","只看高处栖枝"},
    {"Map pins","Repères","Kartenmarker","Indicatori mappa","Marcadores del mapa","Marcadores do mapa","Znaczniki na mapie","Метки карты","지도 표식","地圖標記","マーカー","地图标记"},
    {"Activity","Activité","Aktivität","Attività","Actividad","Atividade","Aktywność","Активность","활동 습성","活動習性","活動パターン","活动规律"},
    {"Write observation log","Enregistrer les observations","Beobachtungen protokollieren","Registra osservazioni","Registrar observaciones","Salvar observações","Zapisz obserwacje","Записать наблюдения","관찰 기록 저장","寫入觀測日誌","観察記録を保存","写入观测日志"},
    {"Reload Grand Bird Watch only","Recharger Grand Bird Watch seul","Nur Grand Bird Watch neu laden","Ricarica solo Grand Bird Watch","Recargar solo Grand Bird Watch","Recarregar só Grand Bird Watch","Wczytaj ponownie tylko GBW","Перезагрузить только GBW","Grand Bird Watch만 다시 불러오기","只重新載入觀鳥模組","観察モッドのみ再読み込み","只重载观鸟模组"},
    {"Listening radius (m)","Rayon d’écoute (m)","Hörradius (m)","Raggio di ascolto (m)","Radio de escucha (m)","Raio de escuta (m)","Promień nasłuchu (m)","Радиус прослушивания (м)","청취 반경 (m)","聽聲搜尋半徑（公尺）","聴取範囲（m）","听声搜索半径（米）"},
    {"Nearby candidates","Oiseaux à proximité","Vögel in der Nähe","Uccelli nelle vicinanze","Aves cercanas","Aves por perto","Ptaki w pobliżu","Птицы поблизости","근처 후보","附近候選","近くの候補","附近候选"},
    {"Extra display","Affichage supplémentaire","Zusatzanzeige","Schermo aggiuntivo","Pantalla adicional","Tela extra","Dodatkowy widok","Дополнительный экран","추가 화면","額外顯示","追加表示","额外显示"},
    {"Listening status","État de l’écoute","Hörstatus","Stato ascolto","Estado de escucha","Estado da escuta","Stan nasłuchu","Состояние прослушивания","청취 상태","聽聲狀態","聴取状態","听声状态"}
};
constexpr const Word& label(unsigned n) {
    return n==1?selectSpecies:n<=18?actions[n-2]:n==19?selectClip:n<=36?variant:controls[n-37];
}
constexpr const Word& link(unsigned n){return pages[n<7?n:n<9?7:8];}
constexpr Word hints[]{
    {"Tests leave wild birds alone.","Les tests épargnent les oiseaux sauvages.","Wildvögel bleiben von Tests unberührt.","I test non toccano gli uccelli selvatici.","Las pruebas no afectan a las aves silvestres.","Os testes preservam as aves silvestres.","Testy nie wpływają na dzikie ptaki.","Тесты не затрагивают диких птиц.","야생 조류에는 영향을 주지 않습니다.","測試會保留野鳥。","テストは野鳥に影響しません。","测试保留野生鸟。"},
    {"Audio only.","Écoute seule.","Nur Ton.","Solo audio.","Solo audio.","Apenas áudio.","Tylko dźwięk.","Только звук.","소리만 재생합니다.","僅播放錄音。","音声のみ再生。","仅播放录音。"},
    {"Select an animation and a variant.","Choisissez une animation et une variante.","Animation und Variante wählen.","Scegli animazione e variante.","Elige una animación y una variante.","Escolha uma animação e uma variante.","Wybierz animację i wariant.","Выберите анимацию и вариант.","동작과 번호를 선택하세요.","選擇動作及編號。","動作と番号を選択します。","选择动作和编号。"},
    {"Changing the mode ends the preview.","Changer de mode termine l’aperçu.","Der Moduswechsel beendet die Vorschau.","Cambiare modalità termina l’anteprima.","Cambiar de modo termina la vista previa.","Trocar o modo encerra a prévia.","Zmiana trybu kończy podgląd.","Смена режима завершает просмотр.","방식을 변경하면 미리 보기가 종료됩니다.","切換方式會結束預覽。","モードを変更するとプレビューが終了します。","切换方式会结束预览。"},
    {"Search once within 500 m.","Recherche unique dans un rayon de 500 m.","Einmalig im Umkreis von 500 m suchen.","Una ricerca entro 500 m.","Una búsqueda en un radio de 500 m.","Uma busca em um raio de 500 m.","Jednorazowe szukanie w promieniu 500 m.","Разовый поиск в радиусе 500 м.","500m 이내를 한 번 검색합니다.","在 500 公尺內搜尋一次。","500 m 以内を一度だけ検索します。","在 500 米内查找一次。"},
    {"Up to 24 habitat pins per group.","24 repères d’habitat maximum par lot.","Bis zu 24 Marker pro Gruppe.","Fino a 24 indicatori per gruppo.","Hasta 24 marcadores por grupo.","Até 24 marcadores por grupo.","Do 24 znaczników na grupę.","До 24 меток в группе.","한 번에 최대 24곳을 표시합니다.","每批最多 24 個標記。","1 組につき最大 24 個表示します。","每批最多 24 个标记。"},
    {"Centered on the waypoint or on you.","Centré sur la destination ou sur vous.","Zentrum ist das Wegziel oder dein Standort.","Centro sulla destinazione o su di te.","Centro en el destino o en tu posición.","Centro no destino ou na sua posição.","Środek na celu lub twojej pozycji.","В центре метка пути или игрок.","경유지 또는 플레이어를 중심으로 합니다.","以導航點或玩家為中心。","目的地またはプレイヤーが中心です。","以导航点或玩家为中心。"},
    {"Also applies to nearby candidates. Step of 25 m.","Vaut aussi pour les oiseaux proches. Pas de 25 m.","Gilt auch für nahe Vögel. Schritte von 25 m.","Anche per gli uccelli vicini. Passi di 25 m.","También para aves cercanas. Pasos de 25 m.","Vale para aves próximas. Passos de 25 m.","Także dla pobliskich ptaków. Krok co 25 m.","Также для ближайших птиц. Шаг 25 м.","근처 후보에도 적용됩니다. 25m씩 조정합니다.","也適用於附近候選。每次調整 25 公尺。","近くの候補にも適用。25 m 刻み。","同时限制听声和附近候选。每次调整 25 米。"},
    {"Debug only. Nearby birds do not count as heard.","Débogage. Les oiseaux proches ne comptent pas comme entendus.","Nur für Tests. Nahe Vögel zählen nicht als gehört.","Solo debug. Gli uccelli vicini non contano come uditi.","Depuración. Las aves cercanas no cuentan como oídas.","Depuração. Aves próximas não contam como ouvidas.","Test. Pobliskie ptaki nie liczą się jako usłyszane.","Для отладки. Птицы рядом не считаются услышанными.","디버그 전용입니다. 주변 새는 들은 것으로 처리되지 않습니다.","僅供除錯。附近的鳥不計為已聽到。","デバッグ専用。近くの鳥は聴取記録に含めません。","仅调试。范围内的活鸟不计作已听到。"},
    {"Debug only. Show the backup view on the phone.","Débogage. Afficher la vue de secours sur le téléphone.","Nur für Tests. Ersatzansicht am Handy anzeigen.","Solo debug. Mostra la vista di riserva sul telefono.","Depuración. Muestra la vista de respaldo en el teléfono.","Depuração. Exibe a tela de reserva no celular.","Test. Pokaż widok zapasowy na telefonie.","Отладка. Показать резервное окно на телефоне.","디버그용 예비 화면을 휴대폰에 표시합니다.","僅供除錯。在手機位置顯示備用畫面。","デバッグ専用。スマホに予備画面を表示します。","仅调试。在手机位置绘制备用画面。"}
};
constexpr const char* hint(unsigned n,unsigned language) {
    if (n==8||n==9||n==15) return hints[1][language];
    if (n<=18||n==38) return hints[0][language];
    if (n<=37) return hints[2][language];
    if (n==41) return hints[3][language];
    if (n==42||n==43) return hints[4][language];
    if (n==49||n==51) return hints[5][language];
    if (n==50) return hints[6][language];
    if (n>=57&&n<=59) return hints[n-50][language];
    return "";
}
constexpr const char* linkHint(unsigned n,unsigned l) {
    if (n==0) return selectSpecies[l];
    if (n==1) return label(57)[l];
    if (n==2) return hints[4][l];
    if (n==3) return hints[0][l];
    if (n==4) return hints[2][l];
    if (n==5) return hints[5][l];
    if (n==6) return label(45)[l];
    return "";
}
constexpr Word ready{"Ready","Prêt","Bereit","Pronto","Listo","Pronto","Gotowe","Готово","준비됨","就緒","準備完了","就绪"};
constexpr Word wait{"Waiting","En attente","Warten","In attesa","En espera","Aguardando","Oczekiwanie","Ожидание","대기 중","等待中","待機中","等待中"};
constexpr Word offline{"Offline","Hors ligne","Offline","Disconnesso","Sin conexión","Desconectado","Rozłączono","Нет связи","연결 끊김","未連線","未接続","未连接"};
constexpr Word online{"Online","En ligne","Verbunden","Connesso","Con conexión","Conectado","Połączono","На связи","연결됨","已連線","接続済み","已连接"};
constexpr Word phoneWait{"Waiting for phone service","En attente du téléphone","Warte auf Handydienst","Attesa servizio telefono","Esperando al teléfono","Aguardando o celular","Oczekiwanie na telefon","Ожидание телефона","휴대폰 서비스 대기 중","等待手機服務","スマホの応答待ち","等待手机服务"};
constexpr Word birds{"Birds","Oiseaux","Vögel","Uccelli","Aves","Aves","Ptaki","Птицы","새","鳥隻","個体数","范围内"};
constexpr Word calls{"Calling species","Espèces entendues","Rufende Arten","Specie udite","Especies oídas","Espécies ouvidas","Słyszane gatunki","Видов на слух","울음소리 종 수","鳴聲種類","鳴き声の種類","鸣声种数"};
constexpr Word off{"Off","Désactivé","Aus","No","No","Desligado","Wyłączono","Выкл.","꺼짐","關閉","オフ","关闭"};
constexpr Word unavailable{"Unavailable","Indisponible","Nicht verfügbar","Non disponibile","No disponible","Indisponível","Niedostępne","Недоступно","사용 불가","暫時無法使用","利用不可","暂不可用"};
constexpr Word failed{"Failed","Échec","Fehler","Errore","Error","Falha","Błąd","Сбой","실패","失敗","失敗","失败"};
constexpr Word loaded{"Loaded","Chargé","Geladen","Caricato","Cargado","Carregado","Wczytano","Загружено","불러옴","已載入","読込済み","已加载"};
constexpr Word registered{"Registered","Enregistré","Registriert","Registrato","Registrado","Registrado","Zarejestrowano","Добавлено","등록됨","已登錄","登録済み","已注册"};
constexpr Word newest{"Newest","Plus récent","Neuester","Più recente","Más reciente","Mais recente","Najnowszy","Новая","최근 발견","最新","最新","最新"};
constexpr Word nearest{"Nearest","Plus proche","Nächster","Più vicino","Más cercano","Mais próximo","Najbliższy","Ближайшая","가장 가까움","最近","最寄り","最近"};
constexpr Word none{"No search yet","Aucune recherche","Noch keine Suche","Nessuna ricerca","Sin búsquedas","Nenhuma busca","Brak wyszukiwań","Поиска не было","검색 전","尚未搜尋","未検索","未查找"};
constexpr Word miss{"Not found","Introuvable","Nicht gefunden","Non trovato","Sin resultados","Não encontrado","Nie znaleziono","Не найдено","찾지 못함","未找到","見つかりません","未找到"};
constexpr Word lost{"Bird lost","Oiseau perdu","Vogel verloren","Uccello perso","Ave perdida","Ave perdida","Utracono ptaka","Птица потеряна","새를 놓침","失去目標","見失いました","目标丢失"};
constexpr Word marked{"Marked","Repéré","Markiert","Segnato","Marcado","Marcado","Oznaczono","Отмечено","표시됨","已標記","マーク済み","已标记"};
constexpr Word player{"Player","Joueur","Spieler","Giocatore","Jugador","Jogador","Gracz","Игрок","플레이어","玩家","プレイヤー","玩家"};
constexpr Word waypoint{"Waypoint","Destination","Wegpunkt","Destinazione","Destino","Destino","Cel","Точка","경유지","導航點","目的地","导航点"};
constexpr Word hidden{"Hidden","Masqué","Versteckt","Nascosto","Oculto","Oculto","Ukryty","Скрыто","숨김","隱藏","非表示","隐藏"};
constexpr Word periods[]{
    {"Feeds in shallows at night","Pêche de nuit en eau peu profonde","Nachtjagd im Flachwasser","Pesca notturna in acque basse","Pesca de noche en aguas bajas","Pesca à noite em águas rasas","Nocą żeruje na płyciznach","Ночью кормится на мелководье","밤에 얕은 물에서 먹이를 찾음","白天休息，夜間到淺水區覓食","日中は休み、夜は浅瀬で採餌","白天栖息，夜晚到浅水区觅食"},
    {"Feeds and sings by day","Chante et se nourrit le jour","Frisst und singt tagsüber","Mangia e canta di giorno","Come y canta de día","Come e canta de dia","Za dnia żeruje i śpiewa","Днём кормится и поёт","낮에 먹이를 찾고 노래함","白天覓食鳴唱，夜間休息","日中に採餌し、さえずる","白天觅食鸣唱，夜间栖息"},
    {"Flies and calls at night","Vole et crie la nuit","Fliegt und ruft nachts","Vola e canta di notte","Vuela y canta de noche","Voa e canta à noite","Nocą lata i nawołuje","Ночью летает и кричит","밤에 날고 울음","白天伏睡，夜間飛行鳴叫","日中は休み、夜は飛び回り鳴く","白天伏睡，夜间飞行鸣叫"}
};
constexpr Word states[]{
    {"No preview","Aucun aperçu","Keine Vorschau","Nessuna anteprima","Sin vista previa","Sem prévia","Brak podglądu","Нет просмотра","미리 보기 없음","尚未預覽","未再生","暂无预览"},
    {"Queued","En file","Vorgemerkt","In coda","En cola","Na fila","W kolejce","В очереди","대기열","排隊中","順番待ち","排队中"},
    {"Loading","Chargement","Lädt","Caricamento","Cargando","Carregando","Wczytywanie","Загрузка","불러오는 중","載入中","読込中","加载中"},
    {"Starting","Démarrage","Startet","Avvio","Iniciando","Iniciando","Start","Запуск","시작 중","啟動中","開始中","启动中"},
    {"Playing","Lecture","Wiedergabe","Riproduzione","Reproduciendo","Reproduzindo","Odtwarzanie","Проигрывание","재생 중","播放中","再生中","播放中"},
    {"Last frame","Dernière image","Letztes Bild","Ultimo fotogramma","Último fotograma","Último quadro","Ostatnia klatka","Последний кадр","마지막 프레임","最後一格","最終フレーム","最后一帧"},
    failed,
    {"Clearing","Nettoyage","Entfernen","Pulizia","Limpiando","Limpando","Usuwanie","Очистка","정리 중","清理中","消去中","清理中"}
};
} // namespace gbwmenu
