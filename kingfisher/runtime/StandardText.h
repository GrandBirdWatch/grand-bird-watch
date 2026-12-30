#pragma once
#include "../phone/Language18.h"
#include "../phone/MenuText18.h"
#include <atomic>
#include <string_view>

// Standard VISE 0.9.5 has several controls absent from the Tequila build.
namespace gbwstd {
using gbwmenu::Word;
inline std::atomic<unsigned> current{};
constexpr Word back{"Back","Retour","Zurück","Indietro","Volver","Voltar","Wstecz","Назад","뒤로","返回上層","戻る","返回上级"};
constexpr Word help{"Birds and phone","Oiseaux et téléphone","Vögel und Handy","Uccelli e telefono","Aves y móvil","Aves e celular","Ptaki i telefon","Птицы и телефон","새와 휴대폰","鳥類與手機","鳥とスマホ","鸟类调试与手机 APP","Aves y celular"};
constexpr Word common{"General animations","Animations communes","Allgemeine Animationen","Animazioni comuni","Animaciones comunes","Animações comuns","Wspólne animacje","Общие анимации","공통 동작","通用動作","共通動作","通用动作"};
constexpr Word findKf{"Find kingfisher (120 m)","Trouver le martin-pêcheur (120 m)","Eisvogel suchen (120 m)","Cerca martin pescatore (120 m)","Buscar martín pescador (120 m)","Buscar guarda-rios (120 m)","Szukaj zimorodka (120 m)","Найти зимородка (120 м)","물총새 찾기 (120m)","尋找翠鳥（120 公尺）","カワセミを探す（120m）","查找翠鸟一次（120 米）"};
constexpr Word find{"Search once (120 m)","Rechercher une fois (120 m)","Einmal suchen (120 m)","Cerca una volta (120 m)","Buscar una vez (120 m)","Buscar uma vez (120 m)","Szukaj raz (120 m)","Искать один раз (120 м)","한 번 찾기 (120m)","尋找一次（120 公尺）","一度だけ探す（120m）","查找一次（120 米）"};
constexpr Word last{"Last search (120 m)","Dernière recherche (120 m)","Letzte Suche (120 m)","Ultima ricerca (120 m)","Última búsqueda (120 m)","Última busca (120 m)","Ostatnie wyszukiwanie (120 m)","Последний поиск (120 м)","마지막 검색 (120m)","上次尋找（120 公尺）","前回の検索（120m）","上次查找（120 米）"};
constexpr Word pin{"Mark one bird for up to 60 s.","Marque un oiseau pendant 60 s au maximum.","Markiert einen Vogel bis zu 60 s lang.","Segna un uccello per 60 s al massimo.","Marca un ave hasta 60 s.","Marca uma ave por até 60 s.","Oznacza jednego ptaka na maks. 60 s.","Отметить одну птицу на срок до 60 с.","한 마리를 최대 60초간 표시합니다.","標記一隻鳥，最多 60 秒。","鳥を1羽、最大60秒間マークします。","只查找一次，最多标记一只 60 秒。丢失后不再搜索。"};
constexpr Word spawn{"Spawn in view","Créer dans le champ de vision","Im Blickfeld platzieren","Crea in vista","Generar a la vista","Criar à vista","Utwórz w polu widzenia","Создать в поле зрения","시야 내에 생성","在眼前生成","目の前に出現させる","在眼前生成"};
constexpr Word spawnMode{"Spawn mode","Mode d'apparition","Platzierung","Modalità di comparsa","Modo de aparición","Modo de geração","Tryb tworzenia","Способ появления","생성 방식","生成方式","出現方法","生成方式"};
constexpr Word natural{"Natural behavior","Comportement naturel","Natürliches Verhalten","Comportamento naturale","Conducta natural","Comportamento natural","Naturalne zachowanie","Обычное поведение","자연스러운 행동","依自然習性活動","自然な行動","按自然习性活动"};
constexpr Word perch{"Spawn on a waterside branch","Créer sur une branche au bord de l'eau","Auf Ast am Wasser platzieren","Crea su un ramo sull'acqua","Generar en una rama junto al agua","Criar num galho à beira da água","Utwórz na gałęzi nad wodą","Создать на ветке у воды","물가의 가지에 생성","在水邊棲枝生成翠鳥","水辺の枝に出現させる","在水边栖枝生成翠鸟"};
constexpr Word site{"Spawn in nearby habitat","Créer dans un habitat proche","Im nahen Lebensraum platzieren","Crea in un habitat vicino","Generar en un hábitat cercano","Criar em habitat próximo","Utwórz w pobliskim siedlisku","Создать в ближайшем месте обитания","인근 서식지에 생성","在附近棲息地生成","近くの生息地に出現させる","在附近栖息地生成"};
constexpr Word wild{"Wild birds","Oiseaux sauvages","Wildvögel","Uccelli selvatici","Aves silvestres","Aves silvestres","Dzikie ptaki","Дикие птицы","야생 조류","野鳥","野鳥","野外自然生成"};
constexpr Word rate{"Wild kingfisher frequency","Fréquence des martins-pêcheurs","Häufigkeit der Eisvögel","Frequenza del martin pescatore","Frecuencia del martín pescador","Frequência do guarda-rios","Częstość zimorodków","Частота появления зимородков","야생 물총새 출현 빈도","野生翠鳥出現頻率","野生のカワセミの出現頻度","野生翠鸟出现频率"};
constexpr Word nearby{"Wild kingfishers (120 m)","Martins-pêcheurs sauvages (120 m)","Wilde Eisvögel (120 m)","Martin pescatori selvatici (120 m)","Martines pescadores (120 m)","Guarda-rios selvagens (120 m)","Dzikie zimorodki (120 m)","Дикие зимородки (120 м)","야생 물총새 (120m)","野生翠鳥（120 公尺）","野生のカワセミ（120m）","野生翠鸟（120 米）"};
constexpr Word refresh{"Refresh nearby wild birds","Renouveler les oiseaux proches","Wildvögel in der Nähe erneuern","Rigenera gli uccelli vicini","Regenerar aves cercanas","Recriar aves próximas","Odśwież pobliskie ptaki","Обновить птиц поблизости","주변 야생 조류 새로 고침","重新生成附近野鳥","近くの野鳥を再出現させる","刷新附近野生鸟"};
constexpr Word respawn{"Wild bird refresh","Renouvellement des oiseaux","Wildvögel erneuern","Rigenerazione uccelli","Regeneración de aves","Recriação de aves","Odświeżanie ptaków","Обновление птиц","야생 조류 갱신","野鳥重新生成","野鳥の再出現","野生鸟刷新"};
constexpr Word automatic{"Auto-scan for branches","Recherche auto de perchoirs","Automatische Astsuche","Ricerca automatica di posatoi","Buscar posaderos automáticamente","Busca automática de poleiros","Automatyczne szukanie gałęzi","Автопоиск веток","나뭇가지 자동 검색","自動搜尋棲枝","止まり木の自動検索","自动搜索栖枝"};
constexpr Word scale{"Toggle 10x size","Taille x10","Zehnfache Größe umschalten","Attiva dimensione 10x","Alternar tamaño x10","Alternar tamanho 10x","Przełącz rozmiar 10x","Изменить размер в 10 раз","10배 크기 전환","切換十倍大小","サイズを10倍に切り替える","切换十倍大小"};
constexpr Word habitat{"Habitat","Habitat","Lebensraum","Habitat","Hábitat","Habitat","Siedlisko","Место обитания","서식지","棲息地","生息地","栖息地"};
constexpr Word maintenance{"Diagnostics","Diagnostic","Diagnose","Diagnostica","Diagnóstico","Diagnóstico","Diagnostyka","Диагностика","진단","診斷維護","診断","诊断维护"};
constexpr Word points{"Show all spawn sites","Afficher les sites d'apparition","Alle Orte anzeigen","Mostra tutti i punti","Mostrar puntos de aparición","Mostrar locais de geração","Pokaż miejsca pojawiania się","Показать точки появления","모든 생성 지점 표시","地圖顯示全部生成點","全出現地点を表示","地图显示全部生成点"};
constexpr Word population{"Bird population","Population d'oiseaux","Vogelbestand","Popolazione di uccelli","Población de aves","População de aves","Populacja ptaków","Популяция птиц","조류 개체군","鳥類族群","鳥の個体数","鸟类种群"};
constexpr Word state{"Status","État","Status","Stato","Estado","Estado","Stan","Состояние","상태","狀態","状態","状态"};
constexpr Word counts{"Spawned / pending / failed","Créés / en attente / échecs","Erstellt / offen / Fehler","Creati / in attesa / errori","Generados / en espera / fallos","Criados / pendentes / falhas","Utworzone / w kolejce / błędy","Создано / в очереди / ошибки","생성 / 대기 / 실패","已生成 / 等待 / 失敗","出現 / 待機 / 失敗","已生成 / 等待 / 失败"};
constexpr Word prey{"Prey","Proie","Beute","Preda","Presa","Presa","Zdobycz","Добыча","먹이","獵物","獲物","猎物"};
constexpr Word sightings{"Sightings / calls","Observations / cris","Sichtungen / Rufe","Avvistamenti / versi","Avistamientos / cantos","Avistamentos / cantos","Obserwacje / głosy","Встречи / крики","발견 / 울음소리","發現 / 鳥鳴","発見 / 鳴き声","发现 / 鸟鸣"};
constexpr Word meals{"Hunts / returns / meals","Chasses / retours / repas","Jagd / Rückkehr / Fressen","Cacce / ritorni / pasti","Cazas / regresos / comidas","Caçadas / retornos / refeições","Polowania / powroty / posiłki","Охота / возврат / еда","사냥 / 복귀 / 식사","捕獵 / 返回 / 進食","狩り / 帰還 / 捕食","捕猎 / 返回 / 进食"};
constexpr Word logs{"Log entries","Entrées du journal","Logeinträge","Voci del registro","Entradas de registro","Entradas do registro","Wpisy w dzienniku","Записи в журнале","로그 수","日誌筆數","ログ件数","日志条数"};
constexpr Word log{"Write debug log","Écrire le journal de débogage","Debug-Log schreiben","Scrivi registro di debug","Guardar registro de depuración","Gravar registro de depuração","Zapisz dziennik testów","Записать журнал отладки","디버그 로그 기록","寫入除錯日誌","デバッグログに記録","写入调试日志"};
constexpr Word size{"New bird size","Taille des nouveaux oiseaux","Größe neuer Vögel","Dimensione nuovi uccelli","Tamaño de las nuevas aves","Tamanho das novas aves","Rozmiar nowych ptaków","Размер новых птиц","새로 생성할 새의 크기","新鳥大小","新しい鳥のサイズ","新鸟大小"};
constexpr Word wildCounts{"Wild / test / pending","Sauvages / test / attente","Wild / Test / offen","Selvatici / test / attesa","Silvestres / prueba / espera","Silvestres / teste / espera","Dzikie / test / kolejka","Дикие / тест / очередь","야생 / 테스트 / 대기","野生 / 測試 / 等待","野生 / テスト / 待機","野生 / 测试 / 等待"};
constexpr Word timeout{"Timed out","Délai dépassé","Zeitüberschreitung","Tempo scaduto","Tiempo agotado","Tempo esgotado","Upłynął limit czasu","Время вышло","시간 초과","逾時","タイムアウト","超时"};
constexpr Word stopped{"Stopped","Arrêté","Gestoppt","Interrotto","Detenido","Interrompido","Zatrzymano","Остановлено","중지됨","已停止","停止","已停止"};
constexpr Word done{"Done","Terminé","Fertig","Completato","Terminado","Concluído","Gotowe","Готово","완료","已完成","完了","已完成"};
constexpr Word unknown{"Unknown origin","Origine inconnue","Herkunft unbekannt","Origine ignota","Origen desconocido","Origem desconhecida","Nieznane pochodzenie","Происхождение неизвестно","출처 불명","來源不明","出所不明","来源不明"};
constexpr Word branch{"Perched","Perché","Auf dem Ast","Sul ramo","Posado","Empoleirado","Na gałęzi","На ветке","나뭇가지에 앉음","已落枝","枝に止まる","已落枝"};
constexpr Word caught{"Caught","Capturée","Gefangen","Catturata","Atrapada","Capturada","Złowiona","Поймана","잡음","已捕獲","捕獲","已捕获"};
constexpr Word searching{"Searching","Recherche","Suche läuft","Ricerca","Buscando","Buscando","Wyszukiwanie","Поиск","검색 중","搜尋中","検索中","正在搜索"};
constexpr Word lookDown{"Aim at flat ground","Visez un sol plat","Auf ebenen Boden zielen","Inquadra un terreno piano","Apunta al suelo llano","Mire no chão plano","Skieruj kamerę na równy teren","Наведите камеру на ровную землю","평평한 지면을 조준하세요","請對準平地","平らな地面に向ける","请朝向地面"};
constexpr Word freeRoam{"Enter free roam","Passez en mode libre","Freies Spiel starten","Entra in modalità libera","Entra en modo libre","Entre no modo livre","Włącz tryb swobodny","Войдите в свободный режим","자유 모드로 이동하세요","請進入自由探索","フリーモードに移る","请进入自由探索"};
constexpr Word noPerch{"No free branch","Aucune branche libre","Kein freier Ast","Nessun ramo libero","Sin ramas libres","Nenhum galho livre","Brak wolnej gałęzi","Нет свободной ветки","빈 가지 없음","沒有空閒棲枝","空いた枝なし","没有空闲栖枝"};
constexpr Word blocked{"Path blocked","Trajet bloqué","Weg blockiert","Percorso bloccato","Ruta bloqueada","Caminho bloqueado","Droga zablokowana","Путь перекрыт","경로 막힘","路線受阻","経路に障害物あり","路线受阻"};
constexpr Word notVisible{"Out of view","Hors champ","Außer Sicht","Fuori campo","Fuera de vista","Fora de vista","Poza widokiem","Вне поля зрения","시야 밖","不在視野內","視野外","不在视野内"};
constexpr Word inView{"In view","En vue","In Sicht","In vista","A la vista","À vista","W polu widzenia","В поле зрения","시야 내","視野內","視野内","视野内"};
constexpr Word up{"Up","En haut","Oben","In alto","Arriba","Acima","W górę","Сверху","위","上方","上","上方"};
constexpr Word down{"Down","En bas","Unten","In basso","Abajo","Abaixo","W dół","Снизу","아래","下方","下","下方"};
constexpr Word shore{"Shore","Rive","Ufer","Riva","Orilla","Margem","Brzeg","Берег","물가","岸邊","岸辺","岸边"};
constexpr Word shallows{"Shallows","Hauts-fonds","Flachwasser","Secche","Bajos","Água rasa","Płycizna","Мелководье","얕은 물","淺灘","浅瀬","浅滩"};
constexpr Word ground{"Ground","Sol","Boden","Suolo","Suelo","Solo","Ziemia","Земля","지면","地面","地面","地面"};
constexpr Word edge{"Hunting edge","Lisière de chasse","Jagdrand","Margine di caccia","Zona de caza","Área de caça","Teren łowów","Край охоты","사냥터","覓食林緣","狩り場","觅食林缘"};
constexpr Word roost{"Roost","Perchoir","Ruheplatz","Posatoio","Posadero","Poleiro","Nocleg","Насест","횃대","棲地","ねぐら","栖地"};
constexpr Word elevated{"Elevated","En hauteur","Erhöht","In alto","Elevado","Elevado","Wysoko","На высоте","높은 곳","高處","高所","高处"};
constexpr Word hits{"Strikes","Attaques","Angriffe","Attacchi","Ataques","Ataques","Ataki","Удары","공격","出擊","攻撃","出击"};
constexpr Word rescan{"Check resources","Vérifier les ressources","Ressourcen prüfen","Verifica risorse","Verificar recursos","Verificar recursos","Sprawdź zasoby","Проверьте ресурсы","리소스 확인","檢查資源","リソースを確認","检查资源"};
constexpr Word noAudio{"Recording unavailable","Enregistrement indisponible","Aufnahme nicht verfügbar","Registrazione non disponibile","Grabación no disponible","Gravação indisponível","Nagranie niedostępne","Запись недоступна","녹음 사용 불가","錄音暫時無法使用","録音を利用できません","录音暂不可用"};
constexpr Word noSite{"No suitable habitat","Aucun habitat adapté","Kein geeigneter Lebensraum","Nessun habitat idoneo","Sin hábitat adecuado","Nenhum habitat adequado","Brak siedliska","Нет подходящего места","적합한 서식지 없음","沒有適合的棲地","生息地なし","没有合适的栖息地"};
constexpr Word noWater{"No suitable water","Aucun point d'eau adapté","Kein geeignetes Gewässer","Nessuna acqua adatta","Sin agua adecuada","Sem água adequada","Brak odpowiedniej wody","Нет подходящего водоёма","적합한 물가 없음","沒有適合的水域","適した水場なし","没有合适的水面"};
inline const Word& direction(std::string_view s) {
    if(s=="Hidden") return gbwmenu::hidden;
    if(s=="Ready") return gbwmenu::ready;
    if(s=="Loading") return gbwmenu::states[2];
    if(s=="Right") return gbwmenu::views[0];
    if(s=="Left") return gbwmenu::views[3];
    if(s=="Behind") return gbwmenu::views[4];
    if(s=="Up") return up;
    if(s=="Down") return down;
    if(s=="In view") return inView;
    if(s=="Off") return gbwmenu::off;
    if(s=="Not found") return gbwmenu::miss;
    if(s=="Bird lost") return gbwmenu::lost;
    return gbwmenu::wait;
}
// Feedback is also used in the developer log. Keep its original diagnostic
// intact there, and translate the status at the menu boundary.
inline const char* feedback(const char* text,unsigned l) {
    namespace m=gbwmenu;
    const std::string_view s(text);
    const bool chinese=!s.empty() && static_cast<unsigned char>(s.front())>=128;
    if((l==12 && chinese) || (l==0 && !chinese)) return text;
    if(s=="就绪") return m::ready[l];
    if(s=="请进入自由探索") return freeRoam[l];
    if(s=="正在标记翠鸟" || s=="已标记所选鸟") return m::marked[l];
    if(s=="120 米内没有找到翠鸟" || s=="120 米内没有找到该鸟") return m::miss[l];
    if(s=="120 米内没有合适的空闲栖息地") return noSite[l];
    if(s=="120 米内没有栖枝" || s=="镜头内没有空闲栖枝" || s=="No native perch within 25 m" ||
       s=="请将镜头对准空闲栖枝" || s=="Low flight, no perch" || s=="Caught fish - no perch") return noPerch[l];
    if(s=="正在刷新" || s=="正在刷新附近野生鸟") return respawn[l];
    if(s=="等待生成" || s=="等待生成固定鸟" || s=="等待在栖枝生成" || s=="等待生成预览鸟" ||
       s=="等待乌鸫模型就绪" || s=="Waiting for model" || s=="等待脚本就绪" || s=="请等待生成和清理完成") return m::states[1][l];
    if(s=="已生成预览鸟" || s=="已生成，可单次查找" || s=="Meal complete" || s=="已解除栖枝固定" ||
       s=="已清除全部测试鸟" || s=="已结束预览" || s=="已吞下鱼，停在枝头") return done[l];
    if(s=="模型加载超时" || s=="Fishing search timed out") return timeout[l];
    if(s=="10x - spawn a new bird") return "10x";
    if(s=="1x - spawn a new bird") return "1x";
    if(s=="Recording unavailable" || s=="鸣唱录音暂不可用" || s=="警戒录音暂不可用" || s=="录音暂不可用") return noAudio[l];
    if(s=="已播放翠鸟枝头鸣声") return m::actions[7][l];
    if(s=="已播放翠鸟飞行叫声") return m::actions[6][l];
    if(s=="正在试听乌鸫警戒声") return m::actions[13][l];
    if(s=="翠鸟正在鸣叫") return m::states[4][l];
    if(s=="请先清除所有测试鸟" || s=="测试翠鸟已达上限，请先清除") return m::label(38)[l];
    if(s=="正在清理测试鸟" || s=="正在结束鸟类任务") return m::states[7][l];
    if(s=="测试已停止" || s=="Interrupted - see log" || s=="清理未完成，已取消播放") return stopped[l];
    if(s=="正在测试捕鱼" || s=="Flying to water") return m::actions[0][l];
    if(s=="已到起飞点") return m::clips[0][l];
    if(s=="已返回栖枝" || s=="已落枝" || s=="Rested on branch") return branch[l];
    if(s=="请对准空旷干地或浅水" || s=="请将镜头对准地面" || s=="坐标无效") return lookDown[l];
    if(s=="Searching around bird" || s=="Searching out to 25 m" || s=="正在生成翠鸟并寻找落脚点" ||
       s=="正在寻找栖枝附近的水面" || s=="正在检查捕鱼路线") return searching[l];
    if(s=="Busy - stop current test" || s=="当前动作未结束，请稍后再试") return m::wait[l];
    if(s=="没有进行中的测试") return m::states[0][l];
    if(s=="已请求重载观鸟模组") return m::label(56)[l];
    if(s=="Perch path blocked" || s=="Fishing route blocked" || s=="Dive too close to player") return blocked[l];
    if(s=="Perch left view") return notVisible[l];
    if(s=="No water reading within 50 m" || s=="Ground above water" || s=="Water outside dive height") return noWater[l];
    if(s=="Spawn failed - see log" || s=="重载失败，请查看日志") return m::failed[l];
    return m::unavailable[l];
}
} // namespace gbwstd
