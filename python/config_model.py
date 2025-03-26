from pydantic import BaseModel, Field
from pydantic.networks import IPvAnyAddress
from textwrap import dedent

# TODO replace unknown
class BackendBase(BaseModel):
    enabled: bool = Field(
        False,
        description="Whether the backend is enabled")

    max_timeout: int = Field(
        1000,
        gt=0,
        description="The maximum time to wait for a request in milliseconds")


class DirectConfigModel(BaseModel):
    # TODO: ipv6 ok as well?
    host: IPvAnyAddress = Field(
        "127.0.0.1",
        description="The host to connect to given as an ipv4")
    port: int = Field(
        10000,
        gt=0,
        description="Port to use for connection")
    # INFO: timeout is not needed because direct communication wasn't tested with collectives.


class RedisConfigModel(DirectConfigModel):
    timeout: int = Field(
        gt=0,
        default=1,
        description="Time to wait between polling attempts in milliseconds.")


class S3ConfigModel(BackendBase):
    timeout: int = Field(
        gt=0,
        default=1,
        description="Time to wait between polling attempts in milliseconds.")
    bucket_name: str = Field(
        "romanboe-uploadtest",
        description="Name of storage bucket to use"
    )
    s3_region: str = Field(
        "eu-central-1",
        description="AWS region to use"
    )


class MinioConfigModel(S3ConfigModel):
    host: IPvAnyAddress = Field(
        "127.0.0.1",
        description="The host to connect to given as an ipv4"
    )
    port: int = Field(
        9000,
        gt=0,
        description="Port to use for connection"
    )

class BackendConfig(BaseModel):
    S3: S3ConfigModel
    Redis: RedisConfigModel
    Direct: DirectConfigModel
    Minio: MinioConfigModel


class FaaSModel(BaseModel):
    gib_second_price: float = Field(
        0.0000166667,
        description=dedent("""
            Price per second for a function with one GiB RAM. We assume
            that the prices scale linearly with the amount of RAM (as it is common
            today for the major providers), but other cost structures could easily
            be incorporated.
        """)
    )


class S3Model(BaseModel):
    bandwidth: float = Field(
        50.0,
        description="TODO"
    )
    overhead: float = Field(
        40.4,
        description="TODO"
    )
    transfer_price: float = Field(
        0.0,
        description="Data transfer price (per GB) between a function and object storage"
    )
    download_price: float = Field(
        0.00000043,
        description="Price per 1000 GET request on S3 Object Storage"
    )
    upload_price: float = Field(
        0.0000054,
        description="Price per 1000 PUT request on S3 Object Storage"
    )


class RedisModel(BaseModel):
    bandwidth_single: float = Field(
        100.0,
        description="TODO"
    )
    bandwidth_multiple: float = Field(
        400.0,
        description="TODO"
    )
    overhead: float = Field(
        5.2,
        description="TODO"
    )
    transfer_price: float = Field(
        0.0,
        description="Data transfer price (per GB) between a function and redis storage (=0)."
    )
    instance_price: float =  Field(
        0.0038,
        description="TODO"
    )
    requests_per_hour: int = Field(
        1000,
        description="TODO"
    )
    include_infrastructure_costs: bool = Field(
        True,
        description="TODO"
    )


class DirectModel(BaseModel):
    bandwidth: float = Field(
        400.0,
        description="TODO"
    )
    overhead: float = Field(
        0.34,
        description="TODO"
    )
    transfer_price: float = Field(
        0.0,
        description="Data transfer price (per GB) between a function and another function (=0)."
    )
    vm_price: float = Field(
        0.0134,
        description="The price per hour for a VM that hosts the hole punching server."
    )
    requests_per_hour: int = Field(
        1000,
        description="TODO"
    )
    include_infrastructure_costs: bool = Field(
        True,
        description="TODO"
    )


class ModelConfig(BaseModel):
    FaaS: FaaSModel
    S3: S3Model
    Redis: RedisModel
    Direct: DirectModel
    Minio: S3Model


class FMIConfig(BaseModel):
    backends: BackendConfig
    models: ModelConfig