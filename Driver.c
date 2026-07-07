#include <ntddk.h>
#include <wdm.h>

#define IOCTL_MINE CTL_CODE(FILE_DEVICE_UNKNOWN, 0x800, METHOD_BUFFERED, FILE_ANY_ACCESS)
typedef struct _MY_VALUES {
    LONG64 FirstValue;
    LONG64 SecondValue;
} MY_VALUES, * PMY_VALUES;

UNICODE_STRING name;
UNICODE_STRING symName;
PDEVICE_OBJECT cDev;
volatile LONG64 creates;
volatile LONG64 exits;

DRIVER_UNLOAD DriverUnload;
DRIVER_INITIALIZE DriverEntry;

NTSTATUS MyControl(PDEVICE_OBJECT device, PIRP Irp) {
    UNREFERENCED_PARAMETER(device);
    PIO_STACK_LOCATION loc = IoGetCurrentIrpStackLocation(Irp);
    if (loc->Parameters.DeviceIoControl.InputBufferLength < sizeof(MY_VALUES)) {
        DbgPrint("[KernelDev]: Input buffer too small to fit information");
    }
    switch (loc->Parameters.DeviceIoControl.IoControlCode) {
        case IOCTL_MINE:
            if (loc->Parameters.DeviceIoControl.OutputBufferLength >= sizeof(MY_VALUES)) {
                PMY_VALUES buffer = (PMY_VALUES)Irp->AssociatedIrp.SystemBuffer;
                buffer->FirstValue = creates;
                buffer->SecondValue = exits;
                Irp->IoStatus.Information = sizeof(MY_VALUES);
                Irp->IoStatus.Status = STATUS_SUCCESS;
            }
            else {
                Irp->IoStatus.Status = STATUS_INVALID_PARAMETER;
                Irp->IoStatus.Information = 0;
                IoCompleteRequest(Irp, IO_NO_INCREMENT);
                return STATUS_INVALID_PARAMETER;
            }
            break;
        default:
            Irp->IoStatus.Status = STATUS_INVALID_DEVICE_REQUEST;
            Irp->IoStatus.Information = 0;
            IoCompleteRequest(Irp, IO_NO_INCREMENT);
            return STATUS_INVALID_DEVICE_REQUEST;

    }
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
        IoDeleteDevice(cDev);
        return sym;
    }
    DriverObject->MajorFunction[IRP_MJ_CREATE] = MyCreate;
    DriverObject->MajorFunction[IRP_MJ_CLOSE] = MyClose;

    return STATUS_SUCCESS;
}



