#include <ntddk.h>
#include <wdm.h>

UNICODE_STRING name;
UNICODE_STRING symName;
PDEVICE_OBJECT cDev;
volatile LONG64 creates;
volatile LONG64 exits;

DRIVER_UNLOAD DriverUnload;
DRIVER_INITIALIZE DriverEntry;

NTSTATUS MyControl(PDEVICE_OBJECT device, PIRP Irp) {
    UNREFERENCED_PARAMETER(device);
    Irp->IoStatus.Status = STATUS_SUCCESS;
    Irp->IoStatus.Information = 0;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return STATUS_SUCCESS;
}

NTSTATUS MyCreate(PDEVICE_OBJECT device, PIRP Irp) {
    UNREFERENCED_PARAMETER(device);
    Irp->IoStatus.Status = STATUS_SUCCESS;
    Irp->IoStatus.Information = 0;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return STATUS_SUCCESS;
}

NTSTATUS MyClose(PDEVICE_OBJECT device, PIRP Irp) {
    UNREFERENCED_PARAMETER(device);
    Irp->IoStatus.Status = STATUS_SUCCESS;
    Irp->IoStatus.Information = 0;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return STATUS_SUCCESS;

}

void myCallback(PEPROCESS Process, HANDLE ProcessId, PPS_CREATE_NOTIFY_INFO CreateInfo)
{
    UNREFERENCED_PARAMETER(Process);
    if (CreateInfo != NULL) {
        if (CreateInfo->ImageFileName != NULL) {
            DbgPrint("Process created: %wZ, PID:%p\n", CreateInfo->ImageFileName, ProcessId);
            InterlockedIncrement64(creates);
        }
        return;
    }
    else {
        DbgPrint("Process Exited PID:%p\n", ProcessId);
        InterlockedIncrement64(exits);
        return;
    }
}

void DriverUnload(PDRIVER_OBJECT DriverObject)
{
    UNREFERENCED_PARAMETER(DriverObject);
    PsSetCreateProcessNotifyRoutineEx(myCallback, TRUE);
    IoDeleteSymbolicLink(&symName);
    IoDeleteDevice(cDev);
    DbgPrint("[KernelDev] Unloaded\n");
}

NTSTATUS DriverEntry(
    PDRIVER_OBJECT  DriverObject,
    PUNICODE_STRING RegistryPath)
{
    UNREFERENCED_PARAMETER(RegistryPath);
    DbgPrint("[KernelDev] Loaded! DriverObject at %p\n", DriverObject);
    DriverObject->DriverUnload = DriverUnload;
    RtlInitUnicodeString(&name, L"\\Device\\KernelDev");
    RtlInitUnicodeString(&symName, L"\\DosDevices\\KernelSym");
    NTSTATUS notify = PsSetCreateProcessNotifyRoutineEx(myCallback, FALSE);
    if (notify != STATUS_SUCCESS)
    {
        DbgPrint("[KernelDev] Failed to register process creation callback, or createdevice, createsymbolic: %x\n", notify);
        return notify;
    }
    NTSTATUS create = IoCreateDevice(DriverObject, 0, &name, FILE_DEVICE_UNKNOWN, 0, FALSE, &cDev);
    if (create != STATUS_SUCCESS) {
        DbgPrint("[KernelDev]: Failed to run IoCreateDevice");
        return create;
    }
    NTSTATUS sym = IoCreateSymbolicLink(&symName, &name);
    if (sym != STATUS_SUCCESS) {
        DbgPrint("[KernelDev]: Failed to create symbolic link");
        return sym;
    }
    DriverObject->MajorFunction[IRP_MJ_CREATE] = MyCreate;
    DriverObject->MajorFunction[IRP_MJ_CLOSE] = MyClose;

    return STATUS_SUCCESS;
}



