from google.protobuf.internal import containers as _containers
from google.protobuf.internal import enum_type_wrapper as _enum_type_wrapper
from google.protobuf import descriptor as _descriptor
from google.protobuf import message as _message
from typing import ClassVar as _ClassVar, Iterable as _Iterable, Mapping as _Mapping, Optional as _Optional, Union as _Union

DESCRIPTOR: _descriptor.FileDescriptor

class PrefixEntry(_message.Message):
    __slots__ = ("prefix", "prefix_length", "pointer")
    PREFIX_FIELD_NUMBER: _ClassVar[int]
    PREFIX_LENGTH_FIELD_NUMBER: _ClassVar[int]
    POINTER_FIELD_NUMBER: _ClassVar[int]
    prefix: int
    prefix_length: int
    pointer: int
    def __init__(self, prefix: _Optional[int] = ..., prefix_length: _Optional[int] = ..., pointer: _Optional[int] = ...) -> None: ...

class PrefixEntryUpdate(_message.Message):
    __slots__ = ("prefix_entry", "type")
    class Type(int, metaclass=_enum_type_wrapper.EnumTypeWrapper):
        __slots__ = ()
        SET: _ClassVar[PrefixEntryUpdate.Type]
        DEL: _ClassVar[PrefixEntryUpdate.Type]
    SET: PrefixEntryUpdate.Type
    DEL: PrefixEntryUpdate.Type
    PREFIX_ENTRY_FIELD_NUMBER: _ClassVar[int]
    TYPE_FIELD_NUMBER: _ClassVar[int]
    prefix_entry: PrefixEntry
    type: PrefixEntryUpdate.Type
    def __init__(self, prefix_entry: _Optional[_Union[PrefixEntry, _Mapping]] = ..., type: _Optional[_Union[PrefixEntryUpdate.Type, str]] = ...) -> None: ...

class UpdatePrefixEntriesRequest(_message.Message):
    __slots__ = ("updates",)
    UPDATES_FIELD_NUMBER: _ClassVar[int]
    updates: _containers.RepeatedCompositeFieldContainer[PrefixEntryUpdate]
    def __init__(self, updates: _Optional[_Iterable[_Union[PrefixEntryUpdate, _Mapping]]] = ...) -> None: ...

class CommonResponse(_message.Message):
    __slots__ = ("ok", "msg")
    OK_FIELD_NUMBER: _ClassVar[int]
    MSG_FIELD_NUMBER: _ClassVar[int]
    ok: bool
    msg: str
    def __init__(self, ok: bool = ..., msg: _Optional[str] = ...) -> None: ...
