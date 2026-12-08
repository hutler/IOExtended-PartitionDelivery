# PartitionDelivery

Send a command to a lamp whose World Partition cell is unloaded. The map’s saved endpoint index lets IOExtended queue that delivery, write it to a save slot and deliver it after the lamp streams in.

**Unreal Engine 5.8.4 · IOExtended 0.4.0** · [Plugin](https://github.com/hutler/IOExtended) · [По-русски](#по-русски)

![One queued delivery is saved, restored and delivered after the lamp becomes ready.](media/trace-partition.png)

## Open the project

1. Clone or download this repository. Install **Unreal Engine 5.8.4** and its C++ toolchain. On Windows, use Visual Studio 2022 with **Game development with C++**.
2. Download the matching plugin source and extract it next to `IOExtendedDemo.uproject` so that the descriptor is at `Plugins/IOExtended/IOExtended.uplugin`. [Plugin source ZIP](https://github.com/hutler/IOExtended/releases/download/v0.4.0/IOExtended-0.4.0-Source.zip)
3. Open `IOExtendedDemo.uproject` and allow Unreal to build the C++ modules. The editor opens `/Game/Maps/PartitionDelivery` automatically.

## Try it

1. Open **Window → IOExtended Trace**. In the Output Log run `Automation RunTests IOExtended.PIE.TraceSavedCell`. The test opens this project’s map and starts standalone PIE.
2. The routing probe starts four kilometres from the lamp and emits `Once`. **Waiting** shows that the indexed lamp is offline. **Saved** records a successful disk write.
3. The test reopens the map and loads the slot. The restored command waits while the streaming source moves. **Cell ready** is followed by one **Delivered** event for `TurnOff`.
4. Filter by the delivery receipt to see the command on both sides of the map reload. The test verifies that the lamp changes state once and removes the temporary slot.

The map includes its external actor packages and HLOD assets. After changing a spatial actor’s I/O name or ports, use **Rebuild partition index** in the IOExtended panel and save the changed packages.

## Verify in the editor

Enter `Automation RunTests IOExtended.PIE.TraceSavedCell` in the Output Log. View the result in **Tools → Test Automation**.

## По-русски

Откройте проект в UE 5.8.4 с установленным набором инструментов C++. Распакуйте исходники плагина версии 0.4.0 в папку `Plugins` рядом с `.uproject`. При первом открытии согласитесь на сборку модулей.

В **Output Log** запустите `Automation RunTests IOExtended.PIE.TraceSavedCell`. Проба отправит команду лампе в выгруженной ячейке, сохранит слот, переоткроет карту и подведёт источник стриминга к лампе. В **Trace** можно проследить одну доставку от **Waiting** до **Delivered**.

[MIT license](LICENSE) · [IOExtended documentation](https://github.com/hutler/IOExtended/tree/main/docs)
